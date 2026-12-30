# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Use the RPC and the WebSocket of the telemetry at the same time."""

import re
import socket

from conftest import read_port
from twister_harness import DeviceAdapter

REQUEST = (
    "GET /telemetry HTTP/1.1\r\n"
    "Host: localhost\r\n"
    "Upgrade: websocket\r\n"
    "Connection: Upgrade\r\n"
    "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
    "Sec-WebSocket-Version: 13\r\n\r\n"
)


def read_hello(sock: socket.socket) -> bytes:
    """Return the first message of the telemetry."""
    data = b""
    while True:
        _, _, frame = data.partition(b"\r\n\r\n")
        # A short frame: 2 bytes, and the last one is the length of the message
        if len(frame) >= 2 and len(frame) >= 2 + frame[1]:
            return frame[2 : 2 + frame[1]]
        part = sock.recv(1024)
        assert part, data
        data += part


def test_both(dut: DeviceAdapter, client):
    output = client.read_until("fan.stop")
    start = bytes.fromhex(re.search(r"start ([0-9a-f]{12})", output).group(1))
    port = read_port(dut, "CONFIG_TELEMETRY_WEBSOCKET_PORT")
    for speed in range(20, 100, 10):
        with socket.create_connection(("127.0.0.1", port), timeout=10) as sock:
            client.call(f"fan.set speed={speed}", "Done")
            sock.sendall(REQUEST.encode())
            client.call("fan.state", f"speed = {speed} %")
            # Both name the same start of the device.
            assert start in read_hello(sock)
            client.call("fan.state", f"speed = {speed} %")
