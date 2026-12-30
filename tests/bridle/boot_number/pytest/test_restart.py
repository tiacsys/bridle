# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Start the firmware two times and compare the numbers."""

import re
import subprocess

from twister_harness import DeviceAdapter


def read_number(program: str) -> str:
    # The seed is for the entropy driver. It must have no effect on the number.
    command = [program, '--seed=1']
    output = subprocess.run(command, capture_output=True, text=True, timeout=30, check=True).stdout
    return re.search(r'boot number ([0-9a-f]{12})', output).group(1)


# The firmware ends too fast for the functions of the device adapter.
def test_restart(unlaunched_dut: DeviceAdapter):
    program = str(unlaunched_dut.device_config.build_dir / 'zephyr' / 'zephyr.exe')
    assert read_number(program) != read_number(program)
