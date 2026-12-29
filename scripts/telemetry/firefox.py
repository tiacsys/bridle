# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Drive a headless Firefox with its Marionette protocol. Needs only Python and Firefox."""

import base64
import json
import shutil
import socket
import subprocess
import tempfile
import time
from pathlib import Path


class Firefox:
    """A headless Firefox with its own, empty profile."""

    def __init__(self, width=1280, height=900, dark=False):
        self.profile = tempfile.mkdtemp(prefix="telemetry-page-")
        with socket.socket() as probe:
            probe.bind(("127.0.0.1", 0))
            port = probe.getsockname()[1]
        prefs = {
            "marionette.port": port,
            "ui.systemUsesDarkTheme": int(dark),
            "datareporting.policy.dataSubmissionEnabled": False,
            "app.update.enabled": False,
            "network.captive-portal-service.enabled": False,
            "network.connectivity-service.enabled": False,
        }
        Path(self.profile, "user.js").write_text(
            "".join(f"user_pref({json.dumps(k)}, {json.dumps(v)});\n" for k, v in prefs.items()),
            encoding="utf-8",
        )
        self.process = subprocess.Popen(
            ["firefox", "--headless", "--marionette", "--no-remote", "--profile", self.profile],
            stdout=subprocess.DEVNULL,
            stderr=subprocess.DEVNULL,
        )
        self.serial = 0
        try:
            self._connect(port)
            self.command("WebDriver:NewSession", {})
            self.command("WebDriver:SetWindowRect", {"width": width, "height": height})
        except Exception:
            self.close()
            raise

    def _connect(self, port):
        deadline = time.monotonic() + 30
        while True:
            try:
                self.socket = socket.create_connection(("127.0.0.1", port), timeout=60)
                break
            except OSError:
                if time.monotonic() > deadline or self.process.poll() is not None:
                    raise
                time.sleep(0.2)
        self.stream = self.socket.makefile("rb")
        self._receive()

    def _receive(self):
        size = b""
        while (char := self.stream.read(1)) != b":":
            if not char:
                raise ConnectionError("Firefox closed the connection.")
            size += char
        return json.loads(self.stream.read(int(size)))

    def command(self, name, parameters):
        self.serial += 1
        data = json.dumps([0, self.serial, name, parameters]).encode()
        self.socket.sendall(b"%d:%s" % (len(data), data))
        _, _, error, result = self._receive()
        if error:
            raise RuntimeError(f"{name}: {error['message']}")
        return result

    def open(self, url):
        self.command("WebDriver:Navigate", {"url": url})

    def evaluate(self, expression):
        """The value of a JavaScript expression in the page. It must fit into JSON."""
        script = "return window.eval(arguments[0]);"
        code = f"JSON.stringify({expression})"
        result = self.command("WebDriver:ExecuteScript", {"script": script, "args": [code]})
        return None if result["value"] is None else json.loads(result["value"])

    def screenshot(self, path):
        result = self.command("WebDriver:TakeScreenshot", {"full": False})
        Path(path).write_bytes(base64.b64decode(result["value"]))

    def close(self):
        self.process.terminate()
        try:
            self.process.wait(10)
        except subprocess.TimeoutExpired:
            self.process.kill()
            self.process.wait()
        shutil.rmtree(self.profile, ignore_errors=True)

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()
