# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""Devices rigc accepts but cannot put into the overlay.

The emitter writes I2C and SPI devices and plain groups. A device on any
other bus is mated, claimed and listed like the rest, then left out, so the
build would lack it without a word. This says so."""

from __future__ import annotations

from ..buskind import is_bus_kind
from ..diag import Diagnostic, warning
from ..model import Rig
from .socketmap import Sockets, for_bus_device

#: The bus kinds emitter/overlay.py writes.
_EMITTED = ("i2c", "spi")


def check_unemitted(rig: Rig, sockets: Sockets) -> list[Diagnostic]:
    """One warning per device on a bus the emitter does not write, in rig
    order. A device whose socket did not resolve is skipped: that is
    already an error. Arguments are read-only."""
    diags: list[Diagnostic] = []
    for inst in rig.instances:
        for dev in inst.shield.devices:
            if dev.bus is None or any(is_bus_kind(dev.bus, kind) for kind in _EMITTED):
                continue
            socket = for_bus_device(sockets, inst, dev)
            if socket is None or dev.bus not in socket.buses:
                continue
            diags.append(
                warning(
                    "phys-unemitted",
                    f"'{inst.name}/{dev.name}' is missing from the generated overlay: "
                    f"rigc cannot emit {dev.bus} devices yet\n"
                    f"to use it, add it under '&{socket.buses[dev.bus].label}' in the rig's "
                    "own overlay or the application's",
                    (dev.src, inst.src),
                )
            )
    return diags
