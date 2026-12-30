# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Pins claimed for something else while a bus in use runs on them. Every
case runs the whole analyzer, since the finding needs the resolved sockets
and the net claims of the earlier passes."""

from __future__ import annotations

from rigc.analyzer import analyze
from rigc.diag import WARNING, Diagnostic, SourceRef
from rigc.model import (
    Board,
    BoardSocket,
    BusRef,
    ConnectorType,
    Device,
    FunctionRef,
    Instance,
    Position,
    Rig,
    Shield,
)

_SRC = SourceRef("s.shield", 1)
_SCK, _CS, _FREE = 13, 10, 7
_SPI1 = BusRef(label="spi1", path="/spi@1")


def _ctype() -> ConnectorType:
    names = {_SCK: "D13", _CS: "D10", _FREE: "D7"}
    return ConnectorType(
        name="t",
        positions={n: Position(name=n, index=i, function="gpio") for i, n in names.items()},
        index2name=names,
        bus_proxies=["spi"],
        stackable=True,
        cs_pool={"spi": [_CS]},
        bus_positions={"spi": [_SCK]},
        position_prefix="T_",
    )


def _socket(label: str, pins: dict[int, int], buses: dict[str, BusRef]) -> BoardSocket:
    return BoardSocket(
        label=label,
        path=f"/{label}",
        type_name="t",
        gpio_map={position: ("gpioa", pin, 0) for position, pin in pins.items()},
        buses=buses,
    )


def _device(name: str, bus: str | None = None, position: int | None = None) -> Device:
    dev = Device(
        name=name,
        label=name,
        compatible="vnd,x",
        bus=bus,
        group=None if bus else "gpio",
        reg=None,
        addr_from=None,
        cs_position=None,
        plug="plug" if bus else None,
    )
    if position is not None:
        dev.function_refs.append(FunctionRef(prop="gpios", position=position, flags=0, src=_SRC))
    return dev


def _on(socket: str, name: str, device: Device) -> Instance:
    shield = Shield(name=name, label=name, plugs={"plug": "t"}, devices=[device])
    return Instance(name=name, shield=shield, sockets={"plug": socket})


def _findings(sockets: list[BoardSocket], *instances: Instance) -> list[Diagnostic]:
    board = Board(name="b", sockets={s.label: s for s in sockets})
    _solved, diags = analyze(Rig(name="r", instances=list(instances)), board, {"t": _ctype()})
    return diags


def test_a_gpio_on_the_clock_of_a_bus_in_use_is_a_warning() -> None:
    a = _socket("a", {_SCK: 5, _CS: 6, _FREE: 8}, {"spi": _SPI1})
    diags = _findings(
        [a], _on("a", "log", _device("sd", bus="spi")), _on("a", "led", _device("led0", None, _SCK))
    )
    assert [(d.severity, d.code) for d in diags] == [(WARNING, "phys-bus-pin")]
    assert "D13 (T_D13)" in diags[0].message
    assert "led0: gpios" in diags[0].message
    assert "log/sd" in diags[0].message
    assert _SRC in diags[0].refs


def test_a_free_pin_or_an_unused_bus_is_silent() -> None:
    a = _socket("a", {_SCK: 5, _CS: 6, _FREE: 8}, {"spi": _SPI1})
    spi_device = _on("a", "log", _device("sd", bus="spi"))
    assert _findings([a], spi_device, _on("a", "led", _device("led0", None, _FREE))) == []
    assert _findings([a], _on("a", "led", _device("led0", None, _SCK))) == []


def test_the_same_pin_reached_through_another_socket_is_found() -> None:
    """D7 of socket b is the SoC pin that carries the clock on socket a."""
    a = _socket("a", {_SCK: 5, _CS: 6}, {"spi": _SPI1})
    b = _socket("b", {_FREE: 5}, {})
    diags = _findings(
        [a, b],
        _on("a", "log", _device("sd", bus="spi")),
        _on("b", "led", _device("led0", None, _FREE)),
    )
    assert [d.code for d in diags] == ["phys-bus-pin"]


def test_a_bus_is_in_use_on_every_socket_that_offers_it() -> None:
    """The device sits on socket b; the pin is taken on socket a, which
    offers the same controller, and is reported once, not per socket."""
    a = _socket("a", {_SCK: 5}, {"spi": _SPI1})
    b = _socket("b", {_SCK: 5, _CS: 6}, {"spi": _SPI1})
    diags = _findings(
        [a, b],
        _on("b", "log", _device("sd", bus="spi")),
        _on("a", "led", _device("led0", None, _SCK)),
    )
    assert [d.code for d in diags] == ["phys-bus-pin"]
