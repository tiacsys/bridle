#!/usr/bin/env python3
# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Call the methods of a device over TCP.

Shows the methods of the device, and then reads calls from standard input, one in each line:

    fan.set speed=40

The line "upload FILE" sends a file as a script, with the methods of the group "script", and
the line "wait RUN" reads the result of a run when the run has ended.

The messages follow the schema bridle/subsys/rpc/rpc.cddl. This client is small: if the
connection breaks, it stops. README.rst lists what a complete client does. Needs the Python
package cbor2.
"""

import argparse
import contextlib
import json
import select
import socket
import struct
import sys
import time
from pathlib import Path
from zlib import crc32

import cbor2

OPEN, HELLO, CALL, RESULT, ERROR, DESCRIBE, DESCRIPTION, ALIVE, BYE, EVENT = range(10)


class Client:
    """A session with a device."""

    def __init__(self, host, port):
        self.sock = socket.create_connection((host, port), timeout=5)
        self.last_id = 0
        self.send(OPEN, {"version": 1, "client": "samples/rpc"})
        kind, *content = self.receive()
        if kind != HELLO:
            sys.exit(f"The device answers: {content[2]}")
        self.hello = content[0]
        start, session = self.hello["session"]
        # A recording of the telemetry has the same number of the start.
        version = self.hello.get("app", "without a version")
        print(f"{self.hello['device']} {version}, start {start:012x}, session {session}")

    def send(self, *message):
        data = cbor2.dumps(message)
        self.sock.sendall(struct.pack(">I", len(data)) + data)

    def read(self, size):
        data = b""
        while len(data) < size:
            part = self.sock.recv(size - len(data))
            if not part:
                raise ConnectionError("The device closed the connection")
            data += part
        return data

    def receive(self):
        (size,) = struct.unpack(">I", self.read(4))
        return cbor2.loads(self.read(size))

    def ask(self, kind, *content):
        """Send a call or describe, and return the answer without its id."""
        self.last_id += 1
        self.send(kind, self.last_id, *content)
        while True:
            answer, *content = self.receive()
            if answer in (RESULT, DESCRIPTION, ERROR) and content[0] in (self.last_id, None):
                return answer, content[1:]

    def describe(self):
        """Return the methods with their names, and show them."""
        methods = {}
        group = ""
        for index in range(self.hello["items"]):
            kind, content = self.ask(DESCRIBE, index)
            if kind == ERROR:
                print(content[1])
                continue
            item = cbor2.loads(content[0])
            if "group" in item:
                group = item["group"]
            elif "method" in item:
                methods[f"{group}.{item['method']}"] = item
                print(f"{group}.{item['method']}: {item['help']}")
                for param in item["params"]:
                    limits = f", {param['min']} to {param['max']}" if "min" in param else ""
                    print(f"    {param['name']}: {param['help']}{limits} {param['unit']}")
        return methods

    def upload(self, path):
        """Send a file as the script with its name."""
        data = Path(path).read_bytes()
        # A part and the rest of its call must fit into a message.
        size = self.hello["size"] - 100
        calls = [("begin", {"name": Path(path).stem, "size": len(data), "crc": crc32(data)})]
        for offset in range(0, len(data), size):
            calls.append(("write", {"offset": offset, "data": data[offset : offset + size]}))
        calls.append(("finish", {}))
        for method, params in calls:
            kind, content = self.ask(CALL, "script", method, params)
            if kind == ERROR:
                print(f"Error: {content[1]}")
                return
        print("Done")

    def wait(self, run):
        """Call script.result until the run has ended, and show the result."""
        while True:
            kind, content = self.ask(CALL, "script", "result", {"run": run})
            if kind == ERROR:
                print(f"Error: {content[1]}")
                return
            result = content[0]
            if result["result"] is not None:
                print(", ".join(f"{name} = {result[name]}" for name in ("name", "result", "error")))
                return
            time.sleep(0.2)

    def call(self, methods, line):
        """Call a method, and show the answer."""
        name, *words = line.split()
        if name == "upload":
            self.upload(words[0])
            return
        if name == "wait":
            self.wait(int(words[0]))
            return
        if name not in methods:
            print(f"There is no method {name}")
            return
        params = {}
        for word in words:
            key, _, text = word.partition("=")
            try:
                params[key] = json.loads(text)
            except ValueError:
                params[key] = text
        kind, content = self.ask(CALL, *name.split("."), params)
        if kind == ERROR:
            print(f"Error: {content[1]}")
            return
        units = {field["name"]: field["unit"] for field in methods[name]["result"]}
        texts = [f"{key} = {value} {units[key]}" for key, value in content[0].items()]
        print(", ".join(texts) or "Done")

    def run(self, lines):
        """Read the calls until the end of the input."""
        methods = self.describe()
        while True:
            # If the client is silent for too long, it is lost for the device.
            ready, _, _ = select.select([self.sock, lines], [], [], self.hello["interval"] / 2000)
            if not ready:
                self.send(ALIVE)
            elif self.sock in ready:
                kind, *content = self.receive()
                if kind == EVENT:
                    print(f"Event: {content}")
            else:
                line = lines.readline().decode()
                if not line:
                    break
                if line.strip():
                    self.call(methods, line)
        self.send(BYE)
        while self.receive()[0] != BYE:
            pass


def main():
    parser = argparse.ArgumentParser(
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
        allow_abbrev=False,
    )
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8081)
    args = parser.parse_args()
    sys.stdout.reconfigure(line_buffering=True)
    try:
        # Without a buffer, select() sees each line.
        with open(0, "rb", buffering=0, closefd=False) as lines:
            client = Client(args.host, args.port)
            try:
                client.run(lines)
            except KeyboardInterrupt:
                # The client can be in the middle of an answer. So it does not read messages, it
                # only waits until the device closes the connection.
                client.send(BYE)
                while client.sock.recv(1024):
                    pass
    except OSError as error:
        sys.exit(f"{error}")


if __name__ == "__main__":
    with contextlib.suppress(KeyboardInterrupt):
        main()
