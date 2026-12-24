# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""A shield rigc cannot read is rejected the same way at every front door.

Three programs resolve a promotion target: rigc itself, list_rigs.py (what
a configure runs first) and `west rigs`. Each parses the shield's template
in its own process, so each needs its own proof that a broken one ends in
rigc's diagnostic rather than a traceback.
"""

from __future__ import annotations

import os
import subprocess
import sys

import pytest
from harness import (
    FIXTURES_DIR,
    REPO_ROOT,
    WEST_EXE,
    WEST_TOPDIR,
    subprocess_timeout,
    zephyr_base,
)

_ROOT = FIXTURES_DIR / "broken_shield_root"
_SHIELD = "fixture_unparsable"
_LIST_RIGS = [
    sys.executable,
    str(REPO_ROOT / "scripts" / "list_rigs.py"),
    f"--board-root={_ROOT}",
    "--cmakeformat={NAME}",
]
_WEST_RIGS = [WEST_EXE, "rigs", f"--board-root={_ROOT}"]


@pytest.mark.parametrize(
    "cmd",
    [
        [*_LIST_RIGS, f"--rig={_SHIELD}"],
        [*_LIST_RIGS, f"--rig={_SHIELD};{_SHIELD}"],
        [*_WEST_RIGS, "--explain", _SHIELD],
        [*_WEST_RIGS, "--boards-for", _SHIELD],
    ],
    ids=["list_rigs", "list_rigs-list", "west-explain", "west-boards-for"],
)
def test_an_unparsable_shield_is_a_diagnostic(cmd: list[str]) -> None:
    result = subprocess.run(
        cmd,
        cwd=str(WEST_TOPDIR),
        env={**os.environ, "ZEPHYR_BASE": zephyr_base()},
        capture_output=True,
        text=True,
        timeout=subprocess_timeout(60),
    )
    assert result.returncode == 1, result.stderr
    assert result.stdout == ""
    assert result.stderr.startswith("error[lang-parse]: "), result.stderr
    assert "fixture_unparsable.shield:11" in result.stderr, result.stderr
