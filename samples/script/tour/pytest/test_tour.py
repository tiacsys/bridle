# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Run the scripts of the tour from the shell."""

import time

import pytest
from twister_harness import DeviceAdapter, Shell


def run(dut: DeviceAdapter, command: str, end: str) -> list[str]:
    """Run a command and return all lines until the output matches."""
    dut.write(f'script {command}\n'.encode())
    return dut.readlines_until(regex=end, timeout=10)


@pytest.mark.parametrize(
    'name, end, expected',
    [
        ('hello', 'done', '[hello] Hello from Lua'),
        ('error', 'failed', 'error:7: attempt to perform arithmetic on a nil value'),
        ('teardown', 'failed', 'teardown:10: the test failed'),
        ('teardown', 'failed', '[teardown] power\t0'),
        ('wait', 'failed', '[wait] ready'),
        ('wait', 'failed', 'wait:12: timeout after 1 s'),
        ('parallel', 'done', '[parallel] both ready'),
        ('background', 'done', '[background] ready\ttrue'),
        ('timer', 'done', 'timer:8: warning: timer of 0.1 s expired'),
        ('timer', 'done', '[timer] late\ttrue'),
    ],
)
def test_script(dut: DeviceAdapter, shell: Shell, name: str, end: str, expected: str):
    lines = run(dut, f'start {name}', f'script {name}: {end}')
    # The shell writes a tab as spaces.
    text = '\n'.join(' '.join(line.split()) for line in lines)
    assert ' '.join(expected.split()) in text


@pytest.mark.parametrize(
    'values, end, expected',
    [
        ('', 'done', '[dose] test 1 5 ml'),
        ('volume=3 doses=2 label="test 2"', 'done', '[dose] test 2 2 3 ml'),
        ('volume=30', 'refused', 'dose: parameter volume: more than the maximum 20'),
        ('volume=2.5', 'refused', 'dose: parameter volume: needs a whole number'),
    ],
)
def test_params(dut: DeviceAdapter, shell: Shell, values: str, end: str, expected: str):
    lines = run(dut, f'start dose {values}', f'script dose: {end}')
    text = '\n'.join(' '.join(line.split()) for line in lines)
    assert ' '.join(expected.split()) in text


@pytest.mark.parametrize(
    'command, end, teardown', [('stop', 'stopped', 1), ('abort', 'aborted', 0)]
)
def test_end(dut: DeviceAdapter, shell: Shell, command: str, end: str, teardown: int):
    run(dut, 'start hang', r'\[hang\] power')
    assert any('hang (running)' in line for line in shell.exec_command('script list'))
    lines = run(dut, command, f'script hang: {end}')
    assert sum('[hang] power' in line for line in lines) == teardown


def test_status(dut: DeviceAdapter, shell: Shell):
    shell.exec_command('script start cycle')
    # The script needs some time until it waits.
    for _ in range(20):
        lines = '\n'.join(shell.exec_command('script status'))
        if 'wait_until' in lines:
            break
        time.sleep(0.1)
    assert 'script cycle: main' in lines
    assert 'line 21: waits in parallel' in lines
    assert 'line 16: waits in wait_until' in lines
    run(dut, 'stop', 'script cycle: stopped')


def test_trace(dut: DeviceAdapter, shell: Shell):
    shell.exec_command('script trace on')
    lines = run(dut, 'start hello', 'script hello: done')
    assert any('[hello] trace: line 4' in line for line in lines)

    # The shell must stay usable while the trace prints all the time.
    run(dut, 'start hang', r'\[hang\] trace: line 8')
    run(dut, 'abort', 'script hang: aborted')
    shell.exec_command('script trace off')
    lines = run(dut, 'start hello', 'script hello: done')
    assert not any('trace' in line for line in lines)


def skip_without_prompt(shell: Shell):
    # A firmware without the Lua parser has no prompt.
    if not any('repl' in line for line in shell.exec_command('script --help')):
        pytest.skip('no prompt')


def test_repl(dut: DeviceAdapter, shell: Shell):
    skip_without_prompt(shell)

    def enter(text: str, end: str):
        dut.write(text.encode())
        return dut.readlines_until(regex=end, timeout=10)

    enter('script repl\n', 'script repl')
    enter('6 * 7\r', '^42')
    enter('x = 5\r', 'x = 5')

    # Ctrl+C ends the loop, and the variable stays.
    enter('print("loop") while true do end\r', '^loop')
    enter('\x03', r'\^C')
    # The prompt drops everything that directly follows Ctrl+C.
    time.sleep(0.5)
    enter('x + 1\r', '^6')

    # Paste a function.
    text = 'function f(a)\n    local b = a * 2\n    return b + x\nend\nf(4)\n'
    enter(text, '^13')

    # Ctrl+D ends the prompt, and the shell works again.
    enter('\x04', 'script repl: done')
    assert any('hello' in line for line in shell.exec_command('script list'))


def test_repl_with_script(dut: DeviceAdapter, shell: Shell):
    skip_without_prompt(shell)
    dut.write(b'script repl teardown\n')
    dut.write(b'setup()\r')
    dut.write(b'heater.get()\r')
    dut.readlines_until(regex='^20', timeout=10)
    dut.write(b'teardown()\r')
    dut.readlines_until(regex='^power', timeout=10)
    dut.write(b'\x04')
    dut.readlines_until(regex='script teardown: done', timeout=10)
    shell.exec_command('script status')


def test_stop_while_waiting(dut: DeviceAdapter, shell: Shell):
    run(dut, 'start wait', 'moves 100 ml')
    assert any('wait (running)' in line for line in shell.exec_command('script list'))
    run(dut, 'stop', 'script wait: stopped')
