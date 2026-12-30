# Copyright (c) 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0
"""Unit: model -- `ConnectorType.position_index`, which accepts either
name of a position. test_registry.py covers how a binding and its header
fill in the fields that are written by hand here."""

from __future__ import annotations

from rigc.model import ConnectorType, Position


def _ctype(prefix: str = "ARDUINO_HEADER_R3_") -> ConnectorType:
    """A 2-position type shaped like arduino-r3's own D2/D7, plus one
    unclaimable bus-copper index (11, "MOSI") the same way a real header
    carries SPI copper alongside claimable GPIO positions -- so a test
    can tell "claimable, short name known" apart from "known to the
    header at all"."""
    return ConnectorType(
        name="arduino-r3",
        positions={
            "D2": Position(name="D2", index=2, function="gpio"),
            "D7": Position(name="D7", index=7, function="gpio"),
        },
        index2name={2: "D2", 7: "D7", 11: "MOSI"},
        bus_proxies=[],
        stackable=True,
        cs_pool={},
        position_prefix=prefix,
    )


# ---------------------------------------------------------------- position_index


def test_position_index_resolves_the_short_name() -> None:
    assert _ctype().position_index("D2") == 2


def test_position_index_resolves_the_full_macro_spelling() -> None:
    assert _ctype().position_index("ARDUINO_HEADER_R3_D2") == 2


def test_position_index_returns_none_for_an_unknown_token() -> None:
    assert _ctype().position_index("D99") is None


def test_position_index_returns_none_for_a_macro_spelling_of_an_unknown_position() -> None:
    """ARDUINO_HEADER_R3_D99 strips to "D99", which is not claimable --
    a near-miss macro spelling must not resolve just because it shares
    the real prefix."""
    assert _ctype().position_index("ARDUINO_HEADER_R3_D99") is None


def test_position_index_never_resolves_bus_copper_in_either_spelling() -> None:
    """index2name carries "MOSI" at index 11 (bus copper, no
    plug,positions entry) -- position_index only ever resolves a
    CLAIMABLE position, in either spelling."""
    ctype = _ctype()
    assert ctype.position_index("MOSI") is None
    assert ctype.position_index("ARDUINO_HEADER_R3_MOSI") is None


def test_position_index_with_no_declared_prefix_still_resolves_the_short_name() -> None:
    """A positionless type (i2c-port) carries position_prefix="" -- the
    short-name branch must still work; only the macro-spelling branch is
    unreachable without a prefix."""
    ctype = _ctype(prefix="")
    assert ctype.position_index("D2") == 2
    assert ctype.position_index("ARDUINO_HEADER_R3_D2") is None
