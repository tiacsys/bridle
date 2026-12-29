# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Compare the result of each test of Lua with the expected result."""

import re
from pathlib import Path

from twister_harness import Shell

PASS = ('PASS', '')
NO_TEST_BUILD = ('SKIP', 'needs the test build of Lua')
LEFT_OUT = ('SKIP', 'leaves out all with _soft and _port')
NO_MEMORY = ('SKIP', 'KB, the heap has')


def fail(message):
    return ('FAIL', message)


# The results on a target that has enough memory for each test.
EXPECTED = {
    'api': NO_TEST_BUILD,
    'attrib': fail("attrib.lua:9: module 'io' not found"),
    'big': LEFT_OUT,
    'bitwise': PASS,
    'bwcoercion': PASS,
    'calls': PASS,
    'closure': PASS,
    'code': NO_TEST_BUILD,
    'constructs': PASS,
    'coroutine': PASS,
    'cstack': PASS,
    'db': fail('db.lua:434: bad argument #1 to'),
    'errors': fail('errors.lua:30: assertion failed!'),
    'events': PASS,
    'files': fail('files.lua:10: assertion failed!'),
    'gc': PASS,
    'gengc': PASS,
    'goto': PASS,
    'heavy': PASS,
    'literals': PASS,
    'locals': PASS,
    'main': LEFT_OUT,
    'math': PASS,
    'memerr': NO_TEST_BUILD,
    'nextvar': fail("nextvar.lua:489: attempt to index a nil value (global 'io')"),
    'pm': PASS,
    'sort': PASS,
    'strings': fail('strings.lua:177: assertion failed!'),
    'tpack': PASS,
    'tracegc': PASS,
    'utf8': PASS,
    'vararg': PASS,
    'verybig': PASS,
}

# mps2/an385 has less memory.
EXPECTED_MPS2 = EXPECTED | {
    'coroutine': NO_MEMORY,
    'cstack': NO_MEMORY,
    'gc': NO_MEMORY,
    'locals': NO_MEMORY,
}


def expected(shell: Shell):
    platform = shell._device.device_config.platform
    return EXPECTED_MPS2 if platform.startswith('mps2') else EXPECTED


def heap_size(shell: Shell):
    config = Path(shell._device.device_config.app_build_dir) / 'zephyr' / '.config'
    match = re.search(r'CONFIG_SAMPLE_LUA_TESTS_HEAP_SIZE=(\d+)', config.read_text())
    return int(match[1])


def results(lines):
    found = {}
    for line in lines:
        match = re.search(r'\b(\w+): (PASS|FAIL|SKIP), (.*)', line)
        if match:
            found[match[1]] = (match[2], match[3].strip())
    return found


def check(shell: Shell, name, result, want):
    # With less than 100 MB, the table of memory needs can skip a test. The
    # message of a test that ran out of memory is different, and fails here.
    if heap_size(shell) < 100 * 1024 * 1024 and result[0] == 'SKIP' and NO_MEMORY[1] in result[1]:
        return
    assert result[0] == want[0], f'{name}: {result}, expected {want}'
    assert want[1] in result[1], f'{name}: {result}, expected {want}'


def test_run_all(shell: Shell):
    want = expected(shell)
    lines = shell.exec_command('lua_test run all', timeout=120)
    found = results(lines)

    assert sorted(found) == sorted(want), 'the list of tests changed'
    for name in want:
        check(shell, name, found[name], want[name])

    counts = [sum(f[0] == o for f in found.values()) for o in ('PASS', 'FAIL', 'SKIP')]
    summary = '{} tests: {} passed, {} failed, {} skipped'.format(len(want), *counts)
    assert any(summary in line for line in lines), f'expected "{summary}"'


def test_run_one(shell: Shell):
    """A test runs normally after a failed one and after a skipped one."""
    want = expected(shell)
    for name in ('files', 'utf8', 'api', 'math', 'utf8'):
        lines = shell.exec_command(f'lua_test run {name}', timeout=60)
        check(shell, name, results(lines)[name], want[name])


def test_list(shell: Shell):
    lines = shell.exec_command('lua_test list')
    names = [w for line in lines for w in line.split()[:1] if w in EXPECTED]
    assert sorted(names) == sorted(EXPECTED)


def test_unknown_name(shell: Shell):
    lines = shell.exec_command('lua_test run nothing')
    assert any("no test 'nothing'" in line for line in lines)
