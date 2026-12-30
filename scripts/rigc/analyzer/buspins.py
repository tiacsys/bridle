# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Pins claimed for something else while a bus in use runs on them.

A connector type may offer a position as GPIO although a bus also runs on
it: Arduino D13 is an ordinary pin until something uses SPI. The net check
cannot see that, because using a bus claims no position.

A bus here is its CONTROLLER, not the socket a device sits on. Once any
device uses it, its pins are taken on every board socket that offers it,
which also covers a module behind a carrier.

The finding is a warning, never an error: the connector type says where a
bus conventionally runs, and rigc does not read the board's pinctrl to
confirm it. `--strict` is for whoever wants it to count."""

from __future__ import annotations

from ..diag import Diagnostic, warning
from ..model import Board, ConnectorType, Rig
from .gpio import NetKey, Nets, claim_line, soc_net
from .socketmap import Sockets, for_bus_device


def _bus_users(rig: Rig, sockets: Sockets) -> dict[str, list[str]]:
    """Bus path -> the "instance/device" names that use it."""
    users: dict[str, list[str]] = {}
    for inst in rig.instances:
        for dev in inst.shield.devices:
            if dev.bus is None:
                continue
            socket = for_bus_device(sockets, inst, dev)
            if socket is not None and dev.bus in socket.buses:
                users.setdefault(socket.buses[dev.bus].path, []).append(f"{inst.name}/{dev.name}")
    return users


def check_bus_pins(
    rig: Rig,
    board: Board,
    sockets: Sockets,
    types: dict[str, ConnectorType],
    nets: Nets,
) -> list[Diagnostic]:
    """One warning per pin that `nets` claims and a bus in use runs on, in
    board socket order. All arguments are read-only."""
    users = _bus_users(rig, sockets)
    diags: list[Diagnostic] = []
    reported: set[tuple[NetKey, str]] = set()
    for socket in board.sockets.values():
        ctype = types.get(socket.type_name)
        if ctype is None:
            continue
        for bus_name, bus in socket.buses.items():
            for position in ctype.bus_positions.get(bus_name, []):
                key = soc_net(socket, position)
                claims = nets.get(key, [])
                if bus.path not in users or not claims or (key, bus.path) in reported:
                    continue
                reported.add((key, bus.path))
                diags.append(
                    warning(
                        "phys-bus-pin",
                        f"position {ctype.posname_qualified(position)} of socket '{socket.label}' "
                        f"carries {bus_name} bus '{bus.label}', which is in use, "
                        "but is also claimed by:\n"
                        + "\n".join(claim_line(c, types) for c in claims)
                        + f"\nthe bus is used by: {', '.join(users[bus.path])}",
                        tuple(c.src for c in claims),
                    )
                )
    return diags
