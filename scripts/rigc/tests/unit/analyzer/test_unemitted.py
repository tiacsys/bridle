# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""A device the emitter cannot write is reported, and only such a device."""

from __future__ import annotations

from rigc.analyzer.unemitted import check_unemitted
from rigc.diag import WARNING
from rigc.model import BoardSocket, BusRef, Device, Instance, Rig, Shield


def _codes(bus: str | None, offered: str = "", resolved: bool = True) -> list[tuple[str, str]]:
    dev = Device(
        name="gps",
        label="gps",
        compatible="vnd,gps",
        bus=bus,
        group=None,
        reg=None,
        addr_from=None,
        cs_position=None,
        plug="plug" if bus else None,
    )
    shield = Shield(name="s", label="s", plugs={"plug": "t"}, devices=[dev])
    inst = Instance(name="i", shield=shield, sockets={"plug": "sock"})
    buses = {offered: BusRef(label="b0", path="/b")} if offered else {}
    socket = BoardSocket(label="sock", path="/s", type_name="t", gpio_map={}, buses=buses)
    diags = check_unemitted(
        Rig(name="r", instances=[inst]), {"i": {"plug": socket}} if resolved else {}
    )
    return [(d.severity, d.code) for d in diags]


def test_a_uart_device_is_reported() -> None:
    for bus in ("uart", "uart-gps"):
        assert _codes(bus, bus) == [(WARNING, "phys-unemitted")]


def test_emitted_devices_are_not() -> None:
    for bus in ("i2c", "spi", "spi-sensors"):
        assert _codes(bus, bus) == []
    assert _codes(None) == []


def test_a_device_without_its_bus_is_already_an_error_elsewhere() -> None:
    assert _codes("uart", resolved=False) == []
    assert _codes("uart", "i2c") == []
