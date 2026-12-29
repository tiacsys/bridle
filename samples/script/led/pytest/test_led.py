# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Run the commands of the README. tests/samples/script/led checks the pin."""

from twister_harness import DeviceAdapter, Shell


def test_blink_script(dut: DeviceAdapter, shell: Shell):
    dut.write(b'script start blink\n')
    lines = dut.readlines_until(regex='script blink: ', timeout=10)
    assert any('[blink] blinked 5 times' in line for line in lines)
    assert 'script blink: done' in lines[-1]
    assert 'off' in shell.exec_command('led status')


def test_commands(shell: Shell):
    shell.exec_command('led on')
    assert 'on' in shell.exec_command('led status')
    shell.exec_command('led blink 100 10000')
    assert 'on, blinking' in shell.exec_command('led status')
    shell.exec_command('led off')
    assert 'off' in shell.exec_command('led status')
    lines = shell.exec_command('led blink 0 100')
    assert any('the count must be 1 to 100' in line for line in lines)
