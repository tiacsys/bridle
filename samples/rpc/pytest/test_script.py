# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Send a script with the client of the sample, run it, and lose the client."""

import time
from pathlib import Path

from twister_harness import DeviceAdapter

SCRIPT = Path(__file__).parents[1] / "scripts" / "count.lua"


def test_script(dut: DeviceAdapter, client):
    client.read_until("script.write:")
    client.send(f"upload {SCRIPT}")
    client.read_until("Done")
    client.send('script.start name=count values={"count":1}')
    client.read_until("run = 1")
    dut.readlines_until(regex="script count: done", timeout=10)
    client.send("wait 1")
    client.read_until("result = done")

    client.send('script.start name=count values={"count":60}')
    client.read_until("run = 2")
    # A running script blocks the other services.
    client.send("fan.set speed=40")
    client.read_until("Error: script count, run 2")

    # Without its client, the script stops.
    time.sleep(1)
    client.process.kill()
    lines = dut.readlines_until(regex="script count: stopped", timeout=20)
    assert any("teardown" in line for line in lines)
