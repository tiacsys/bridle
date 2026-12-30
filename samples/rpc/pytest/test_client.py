# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Control the fan with the client of the sample."""

import signal
import time

from twister_harness import DeviceAdapter


def test_client(dut: DeviceAdapter, client):
    output = client.read_until("fan.stop")
    assert output.startswith("rpc sample 1.0.0, start ")
    assert "speed: Speed of the fan, 20 to 100 %" in output
    client.call("fan.set speed=40", "Done")
    dut.readlines_until(regex="fan: 40 %", timeout=10)
    client.call("fan.state", "speed = 40 %")
    client.call("fan.set speed=10", "Error: ")
    client.call("fan.set speed=fast", "Error: ")
    client.call("fan.turn", "There is no method fan.turn")

    # The client has nothing to say, but it is there.
    time.sleep(7)
    client.call("fan.state", "speed = 40 %")

    # The end of the input
    client.process.stdin.close()
    assert client.process.wait(timeout=10) == 0
    dut.readlines_until(regex="fan: Off", timeout=10)


def test_interrupted_client(dut: DeviceAdapter, client):
    client.read_until("fan.stop")
    client.call("fan.set", "Done")
    client.process.send_signal(signal.SIGINT)
    assert client.process.wait(timeout=10) == 0
    lines = dut.readlines_until(regex="fan: Off", timeout=3)
    assert any("The client said goodbye" in line for line in lines)


def test_lost_client(dut: DeviceAdapter, client):
    client.read_until("fan.stop")
    client.call("fan.set", "Done")
    client.process.kill()
    lines = dut.readlines_until(regex="fan: Off", timeout=20)
    assert any("The client is lost" in line for line in lines)
