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
from pathlib import Path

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


@pytest.mark.parametrize(
    "text",
    ["rig:\n  variants: [a\n  name: x\n", "- a\n", "rig: x\n"],
    ids=["not-yaml", "not-a-mapping", "rig-not-a-mapping"],
)
def test_one_unreadable_rig_yml_is_named(text: str, tmp_path: Path) -> None:
    """Finding any rig reads every rig.yml of the board root, so the user
    may have asked for a different rig altogether: the message has to name
    the file at fault."""
    rig_yml = tmp_path / "boards" / "rigs" / "broken" / "rig.yml"
    rig_yml.parent.mkdir(parents=True)
    rig_yml.write_text(text)
    for args in (["--rig=another_rig"], []):
        result = subprocess.run(
            [
                sys.executable,
                str(REPO_ROOT / "scripts" / "list_rigs.py"),
                f"--board-root={tmp_path}",
            ]
            + args,
            env={**os.environ, "ZEPHYR_BASE": zephyr_base()},
            capture_output=True,
            text=True,
            timeout=subprocess_timeout(60),
        )
        assert result.returncode == 1, result.stderr
        assert result.stderr.startswith("ERROR: "), result.stderr
        assert str(rig_yml) in result.stderr, result.stderr


def test_a_revision_after_the_variant_is_refused() -> None:
    """The revision goes with the name, as in a board target. An `@` in an
    option value is none of the grammar's business."""
    for target, refused in (
        ("rig/variant@2", True),
        ("rig@1/variant@2", True),
        ("rig@2/variant", False),
        ("rig:socket=a@2", False),
    ):
        result = subprocess.run(
            [*_LIST_RIGS, f"--rig={target}"],
            env={**os.environ, "ZEPHYR_BASE": zephyr_base()},
            capture_output=True,
            text=True,
            timeout=subprocess_timeout(60),
        )
        assert result.returncode == 1, result.stderr  # no such rig either way
        syntax = f"invalid rig target syntax: '{target}'. Valid format is: name[@rev]"
        assert (syntax in result.stderr) is refused, result.stderr


def test_west_rigs_does_not_offer_the_resolvers_rig_option() -> None:
    """`west rigs --rig X` used to be accepted and ignored, printing the
    full listing as though X had been looked up."""
    result = subprocess.run(
        [*_WEST_RIGS, "--rig", _SHIELD],
        cwd=str(WEST_TOPDIR),
        env={**os.environ, "ZEPHYR_BASE": zephyr_base()},
        capture_output=True,
        text=True,
        timeout=subprocess_timeout(60),
    )
    assert result.returncode == 2, result.stderr
    assert result.stdout == ""
    assert "--rig" in result.stderr, result.stderr
