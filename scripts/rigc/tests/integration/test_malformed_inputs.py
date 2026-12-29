# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Malformed input is REJECTED, never a traceback. HERMETIC.

Every case feeds the real CLI one input file that is broken in a way rigc
used to crash on, and freezes the verdict and the rendered diagnostics --
the wording a user has to act on -- against tests/goldens/<case>/. The
structure of each diagnostic (code, anchor) is unit-tested beside the module
that raises it.

Refreeze with RIGC_REFREEZE=1, as in test_emitted_rejects.py.
"""

from __future__ import annotations

from pathlib import Path

import pytest
from harness import (
    FIXTURES_DIR,
    GOLDENS_DIR,
    assert_fixture_local,
    freeze_or_assert,
    normalize,
    run_expand,
    zephyr_base,
)

_RIGS = FIXTURES_DIR / "boards" / "rigs"
_CONNECTORS = FIXTURES_DIR / "dts" / "unified-connectors"
_INCLUDE = FIXTURES_DIR / "include"
_BOARD_DTS = FIXTURES_DIR / "boards" / "mainboards" / "emitted_rejects_board.dts"

#: fixture rig name (= golden name) -> the one code it must be rejected with
_CASES = {
    "config-element-without-domain": "lang-shield-config",
    "connector-position-not-in-header": "lang-connector-binding",
    "instances-key-left-empty": "lang-schema",
    "malformed-yaml": "lang-parse",
    "strap-not-a-number": "lang-config",
    "unquoted-revision-id": "lang-schema",
}


@pytest.mark.parametrize("name", _CASES)
def test_malformed_input_golden(name: str, tmp_path: Path) -> None:
    rig_dir = _RIGS / name
    # A case brings its own shields or connector types when those are what
    # is broken.
    shield_dirs = [d for d in (rig_dir / "shields",) if d.is_dir()]
    connectors = next((d for d in (rig_dir / "connectors",) if d.is_dir()), _CONNECTORS)
    assert_fixture_local([_BOARD_DTS, connectors, _INCLUDE, *shield_dirs])
    result = run_expand(
        rig_dir / "rig.yml",
        tmp_path / "out",
        board="emitted_rejects_board",
        board_dts=_BOARD_DTS,
        shield_dirs=shield_dirs or [tmp_path],
        connector_dirs=[connectors],
        include_dirs=[_INCLUDE],
    )
    assert result.returncode == 1, result.stderr
    assert result.stderr.startswith(f"error[{_CASES[name]}]: "), result.stderr

    golden_dir = GOLDENS_DIR / name
    freeze_or_assert(golden_dir / "exit_code", f"{result.returncode}\n")
    freeze_or_assert(golden_dir / "stderr.txt", normalize(result.stderr, zephyr_base()))


def test_unreadable_build_info_golden(tmp_path: Path) -> None:
    """A --build-info that does not exist, on a rig that is fine."""
    result = run_expand(
        _RIGS / "empty-rig" / "rig.yml",
        tmp_path / "out",
        board="emitted_rejects_board",
        board_dts=_BOARD_DTS,
        shield_dirs=[tmp_path],
        connector_dirs=[_CONNECTORS],
        include_dirs=[_INCLUDE],
        build_info=FIXTURES_DIR / "no-such-build-info.yml",
    )
    assert "error[phys-board]: --build-info: " in result.stderr, result.stderr
    golden_dir = GOLDENS_DIR / "unreadable-build-info"
    freeze_or_assert(golden_dir / "exit_code", f"{result.returncode}\n")
    freeze_or_assert(golden_dir / "stderr.txt", normalize(result.stderr, zephyr_base()))


@pytest.mark.parametrize(
    ("dts", "named"),
    [
        ("/dts-v1/;\n#include <no/such/header.h>\n/ { };\n", "no/such/header.h"),
        ("/dts-v1/;\n/ { model \"x\"; };\n", "parse error"),
    ],
    ids=["cpp-fails", "dtlib-fails"],
)
def test_unreadable_board_devicetree_is_rejected(dts: str, named: str, tmp_path: Path) -> None:
    """No golden: the detail is cpp's and dtlib's own wording, which is
    not rigc's to pin."""
    board_dts = tmp_path / "board.dts"
    board_dts.write_text(dts)
    result = run_expand(
        _RIGS / "empty-rig" / "rig.yml",
        tmp_path / "out",
        board="broken",
        board_dts=board_dts,
        shield_dirs=[tmp_path],
        connector_dirs=[_CONNECTORS],
        include_dirs=[_INCLUDE],
    )
    assert result.returncode == 1, result.stderr
    assert result.stderr.startswith("error[phys-board]: board 'broken': "), result.stderr
    assert named in result.stderr, result.stderr
