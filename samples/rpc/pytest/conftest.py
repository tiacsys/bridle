# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Start the client of the sample for the firmware of the test."""

import re
import subprocess
import sys
from pathlib import Path

import pytest
from twister_harness import DeviceAdapter

CLIENT = Path(__file__).parents[1] / "client.py"


def read_port(dut: DeviceAdapter, option: str) -> int:
    config = (dut.device_config.build_dir / "zephyr" / ".config").read_text()
    return int(re.search(rf"^{option}=(\d+)$", config, re.MULTILINE).group(1))


class Program:
    """The client with its input and output."""

    def __init__(self, port: int):
        self.process = subprocess.Popen(
            [sys.executable, str(CLIENT), "--port", str(port)],
            stdin=subprocess.PIPE,
            stdout=subprocess.PIPE,
            stderr=subprocess.STDOUT,
            text=True,
        )

    def read_until(self, text: str) -> str:
        """Return the output up to the line with this text."""
        output = ""
        for line in self.process.stdout:
            output += line
            if text in line:
                return output
        raise AssertionError(f"No '{text}' in: {output}")

    def send(self, line: str):
        self.process.stdin.write(line + "\n")
        self.process.stdin.flush()

    def call(self, line: str, answer: str):
        self.send(line)
        first = self.process.stdout.readline()
        assert answer in first, first


@pytest.fixture
def client(dut: DeviceAdapter):
    dut.readlines_until(regex="Port .* at", timeout=20)
    program = Program(read_port(dut, "CONFIG_RPC_TCP_PORT"))
    yield program
    program.process.kill()
    program.process.wait()
