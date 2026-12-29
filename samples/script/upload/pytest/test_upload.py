# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Send a script through the shell and run it.

The test has its own small MCUmgr client, so it needs no other package. The
README shows the upload with smpmgr.
"""

import base64
import binascii
import re
import struct
import subprocess
import time
from pathlib import Path

from twister_harness import DeviceAdapter, Shell

PATH = "/lfs/scripts/blink.lua"
FILE = Path(__file__).parent.parent / "scripts" / "blink.lua"

# The frames of MCUmgr in the lines of a serial port
FIRST = b"\x06\x09"
NEXT = b"\x04\x14"


def cbor(value):
    """Encode an int, a str, bytes, or a dict in CBOR."""

    def head(major, number):
        if number < 24:
            return bytes([major << 5 | number])
        if number < 256:
            return bytes([major << 5 | 24, number])
        return bytes([major << 5 | 25]) + struct.pack(">H", number)

    if isinstance(value, int):
        return head(0, value)
    if isinstance(value, bytes):
        return head(2, len(value)) + value
    if isinstance(value, str):
        return head(3, len(value)) + value.encode()
    return head(5, len(value)) + b"".join(cbor(k) + cbor(v) for k, v in value.items())


def request(dut: DeviceAdapter, group: int, command: int, data: dict) -> bytes:
    """Send one command of MCUmgr. Return the CBOR data of the answer."""
    payload = cbor(data)
    # Operation "write", protocol version 2
    packet = struct.pack(">BBHHBB", 0x0A, 0, len(payload), group, 0, command) + payload
    packet += struct.pack(">H", binascii.crc_hqx(packet, 0))
    text = base64.b64encode(struct.pack(">H", len(packet)) + packet)

    # A line has at most 127 characters.
    for start in range(0, len(text), 124):
        dut.write((FIRST if start == 0 else NEXT) + text[start : start + 124] + b"\n")

    line = dut.readlines_until(regex="\x06\x09", timeout=5)[-1]
    answer = base64.b64decode(line.split("\x06\x09")[1].strip())
    # The length, the header of 8 bytes, the data, and the checksum
    return answer[10:-2]


def upload(dut: DeviceAdapter, data: bytes, offset: int, chunk: int = 64) -> int:
    """Send one packet of the file. Return the offset of the answer."""
    content = {"off": offset, "data": data[offset : offset + chunk], "name": PATH}
    if offset == 0:
        content["len"] = len(data)
    # Group "file system", command "file"
    answer = request(dut, 8, 0, content)
    # The answer is {"off": n}.
    match = re.search(rb"coff(.+?)\xff?$", answer, re.DOTALL)
    assert match, answer
    number = match.group(1)
    return number[0] if number[0] < 24 else int.from_bytes(number[1:], "big")


def content(dut: DeviceAdapter, tmp_path: Path) -> bytes:
    """The bytes to send: the text, or for a firmware without parser the
    compiled script."""
    build_dir = Path(dut.device_config.build_dir)
    config = (build_dir / "zephyr" / ".config").read_text()
    if "CONFIG_LUA_PARSER=y" in config:
        return FILE.read_bytes()

    compiler = build_dir / "bridle-luac" / "bridle-luac"
    compiled = tmp_path / "blink.luac"
    subprocess.run([compiler, FILE, compiled], check=True)
    return compiled.read_bytes()


def test_upload(dut: DeviceAdapter, shell: Shell, tmp_path: Path):
    data = content(dut, tmp_path)

    # A transfer that breaks off leaves the script of the firmware.
    assert upload(dut, data, 0) == 64
    lines = "\n".join(shell.exec_command("script list"))
    assert "(file)" not in lines
    assert "blink" in lines

    # After a pause, the upload ends and a new one can start.
    time.sleep(3.5)

    # A complete transfer replaces it.
    offset = 0
    while offset < len(data):
        offset = upload(dut, data, offset)
    lines = "\n".join(shell.exec_command("script list"))
    assert "blink (file)" in lines
    assert "blink (firmware, hidden by a file)" in lines
    shell.exec_command("script start blink")
    # The report comes after the record of the run.
    dut.readlines_until(regex="script blink: done", timeout=5)
    lines = "\n".join(shell.exec_command("script log"))
    # The version is the checksum of the file, also of a compiled one.
    assert re.search(f"blink +{binascii.crc32(data):08x} .* done", lines), lines

    # Nobody can reset the device with MCUmgr. The snippet makes sure of this.
    # Group "operating system", command "reset". The answer is {"rc": 11},
    # "access denied".
    assert b"brc\x0b" in request(dut, 0, 5, {})
    time.sleep(1)
    assert "blink (file)" in "\n".join(shell.exec_command("script list"))
