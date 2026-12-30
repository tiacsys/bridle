# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Pins claimed for something else while a bus in use runs on them.

A connector type may offer a position as GPIO although a bus also runs on
it: Arduino D13 is an ordinary pin until something uses SPI. The net check
cannot see that, because using a bus claims no position.

A bus here is its CONTROLLER, not the socket a device sits on. Once any
device uses it, its pins are taken on every board socket that offers it,
which also covers a module behind a carrier. If a board can put a controller
on several sets of pins, only the set in use counts.

Such a pin is a warning, never an error: the connector type says where a bus
conventionally runs, and rigc does not read the board's pinctrl to confirm
it. `--strict` is for whoever wants it to count.

Controllers are checked against each other, too, see `check_bus_controllers`."""

from __future__ import annotations

from ..diag import Diagnostic, error, warning
from ..model import Board, BoardSocket, BusRef, ConnectorType, Rig
from .gpio import NetKey, Nets, claim_line, soc_net
from .socketmap import Sockets, for_bus_device

#: A controller on one set of pins: the path of the bus, and its pin control
#: state (None: the pins that the board selects).
BusOnPins = tuple[str, str | None]


def _on_pins(bus: BusRef) -> BusOnPins:
    return bus.path, bus.pinctrl


def _bus_users(rig: Rig, sockets: Sockets) -> dict[BusOnPins, list[str]]:
    """The "instance/device" names that use each bus, in rig order."""
    users: dict[BusOnPins, list[str]] = {}
    for inst in rig.instances:
        for dev in inst.shield.devices:
            if dev.bus is None:
                continue
            socket = for_bus_device(sockets, inst, dev)
            if socket is not None and dev.bus in socket.buses:
                key = _on_pins(socket.buses[dev.bus])
                users.setdefault(key, []).append(f"{inst.name}/{dev.name}")
    return users


def check_bus_controllers(
    rig: Rig, board: Board, sockets: Sockets, types: dict[str, ConnectorType]
) -> list[Diagnostic]:
    """A controller can only be on one set of pins, and a pin only belong to one
    controller. An error if the rig needs a controller on two sets of pins, or
    two controllers on the same pins. A warning if it uses a bus while the
    board runs another controller, which the rig does not use, on the same
    pins. All arguments are read-only."""
    users = _bus_users(rig, sockets)
    offers = [
        (socket, name, bus)
        for socket in board.sockets.values()
        for name, bus in socket.buses.items()
    ]
    names = {_on_pins(bus): f"{socket.label}: socket,{name}" for socket, name, bus in offers}
    by_path: dict[str, list[BusOnPins]] = {}
    for key in users:
        by_path.setdefault(key[0], []).append(key)
    labels = {bus.path: bus.label for _socket, _name, bus in offers}

    diags: list[Diagnostic] = []
    for path, keys in by_path.items():
        if len(keys) > 1:
            lines = [f"  {names.get(key, '?')}, used by {', '.join(users[key])}" for key in keys]
            diags.append(
                error(
                    "phys-bus-controller",
                    f"bus '{labels.get(path, path)}' is needed on different pins at the same time, "
                    "but a controller can only be on one set of pins:\n" + "\n".join(lines),
                )
            )

    def pins(socket: BoardSocket, name: str) -> set[NetKey]:
        ctype = types.get(socket.type_name)
        return {soc_net(socket, p) for p in ctype.bus_positions.get(name, [])} if ctype else set()

    used = [(s, name, bus) for s, name, bus in offers if _on_pins(bus) in users]
    clashes: set[frozenset[BusOnPins]] = set()
    for i, (socket, name, bus) in enumerate(used):
        for other_socket, other_name, other in used[i + 1 :]:
            clash = frozenset((_on_pins(bus), _on_pins(other)))
            if bus.path == other.path or clash in clashes:
                continue
            if pins(socket, name) & pins(other_socket, other_name):
                clashes.add(clash)
                diags.append(
                    error(
                        "phys-bus-controller",
                        "two buses in use need the same pins:\n"
                        f"  {socket.label}: socket,{name}, used by "
                        f"{', '.join(users[_on_pins(bus)])}\n"
                        f"  {other_socket.label}: socket,{other_name}, used by "
                        f"{', '.join(users[_on_pins(other)])}",
                        tuple(x for x in (socket.src, other_socket.src) if x),
                    )
                )
    reported: set[tuple[BusOnPins, str]] = set()
    for socket, name, idle in offers:
        # Not in use, but running on the pins that the board selects.
        if idle.path in by_path or idle.pinctrl is not None or not idle.enabled:
            continue
        for other_socket, other_name, bus in used:
            pair = (_on_pins(bus), idle.path)
            if pair in reported or not pins(socket, name) & pins(other_socket, other_name):
                continue
            reported.add(pair)
            diags.append(
                warning(
                    "phys-bus-controller",
                    f"bus '{bus.label}' is used by {', '.join(users[_on_pins(bus)])}, but the "
                    f"board also has '{idle.label}' enabled on the same pins, and its driver "
                    "can take them\n"
                    "if the application does not need it, disable it in an overlay: "
                    f"&{idle.label} {{ status = \"disabled\"; }};\n"
                    "rigc does not read overlays, so it still warns after that",
                    tuple(x for x in (other_socket.src,) if x),
                )
            )
    return diags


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
    reported: set[tuple[NetKey, BusOnPins]] = set()
    for socket in board.sockets.values():
        ctype = types.get(socket.type_name)
        if ctype is None:
            continue
        for bus_name, bus in socket.buses.items():
            for position in ctype.bus_positions.get(bus_name, []):
                key = soc_net(socket, position)
                claims = nets.get(key, [])
                on_pins = _on_pins(bus)
                if on_pins not in users or not claims or (key, on_pins) in reported:
                    continue
                reported.add((key, on_pins))
                diags.append(
                    warning(
                        "phys-bus-pin",
                        f"position {ctype.posname_qualified(position)} of socket '{socket.label}' "
                        f"carries {bus_name} bus '{bus.label}', which is in use, "
                        "but is also claimed by:\n"
                        + "\n".join(claim_line(c, types) for c in claims)
                        + f"\nthe bus is used by: {', '.join(users[on_pins])}",
                        tuple(c.src for c in claims),
                    )
                )
    return diags
