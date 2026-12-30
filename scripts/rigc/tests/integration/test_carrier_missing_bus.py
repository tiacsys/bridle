# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""A carrier passes on a bus that the board does not offer.

The fixture carrier has two plugs, and passes on the SPI of each. One of the
two board sockets has no SPI. Only a shield that uses this bus is refused.
"""

from __future__ import annotations

from pathlib import Path

from harness import FIXTURES_DIR, assert_fixture_local, run_expand

_CONNECTORS = [
    FIXTURES_DIR / "dts" / "multiplug-carrier-connectors",
    FIXTURES_DIR / "dts" / "multibus-connectors",
]
_INCLUDE = FIXTURES_DIR / "include"
_RIGS = FIXTURES_DIR / "boards" / "rigs"
_SHIELDS = [
    _RIGS / "multiplug-carrier-sockets" / "shields",
    _RIGS / "multibus-sockets" / "shields",
]
_BOARD_DTS = FIXTURES_DIR / "boards" / "mainboards" / "multiplug_carrier_board.dts"


def _run(rig: str, out_dir: Path):
    assert_fixture_local([_BOARD_DTS, _INCLUDE, *_CONNECTORS, *_SHIELDS])
    return run_expand(
        _RIGS / rig / "rig.yml",
        out_dir,
        board="multiplug_carrier_fixture_board",
        shield_dirs=_SHIELDS,
        board_dts=_BOARD_DTS,
        bindings_dirs=_CONNECTORS,
        include_dirs=[_INCLUDE],
        connector_dirs=_CONNECTORS,
    )


def test_a_shield_that_does_not_use_the_missing_bus_is_accepted(tmp_path: Path) -> None:
    result = _run("multiplug-carrier-sockets-unused", tmp_path / "out")

    assert result.returncode == 0, result.stderr
    assert "&fx_left_spi {" in (tmp_path / "out" / "rig-gen.overlay").read_text()


def test_a_shield_that_uses_the_missing_bus_is_refused(tmp_path: Path) -> None:
    """The message names the board socket and its plug, and points to it."""
    result = _run("multiplug-carrier-sockets-reject", tmp_path / "out")

    assert result.returncode != 0
    assert result.stderr.count("[phys-subset]") == 1
    assert (
        "'bridge.combined' passes it on from 'fx_right_no_spi' (slot 'right'), "
        "which does not expose socket,spi "
    ) in result.stderr
    assert "multiplug_carrier_board.dts" in result.stderr
