# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""The maps of the Grove base shields fit together.

``tests/shields/grove_base`` compares the GPIO pins of the sockets with the
header of the board, but only some PWM pins and no ADC. This test compares each
PWM and ADC row with the GPIO row of the same signal, and the I2C connectors,
which are wired in parallel, with each other.
"""

from __future__ import annotations

import sys

import pytest
from harness import REPO_ROOT, zephyr_base

sys.path.insert(0, str(REPO_ROOT / "scripts"))

from rigc.analyzer.sockets import compose_socket
from rigc.diag import SourceRef
from rigc.loader.library import load_shield_library
from rigc.model import BoardSocket, BusRef
from rigc.registry import load_types


def _exposed(name: str, tmp_path):
    lib, _diags, _deps = load_shield_library(
        str(tmp_path),
        [str(REPO_ROOT / "boards" / "shields")],
        include_dirs=[str(REPO_ROOT / "include"), f"{zephyr_base()}/include"],
    )
    shield, diags, _deps = lib.resolve(name, "test", SourceRef("test", 1))
    assert diags == []
    assert shield is not None
    return shield.exposes


def _targets(rows: dict) -> dict:
    return {pos: (slot, parent_pos) for pos, (slot, parent_pos, _flags) in rows.items()}


@pytest.mark.parametrize(
    "name", ["grove_base_v1", "grove_base_v2", "grove_base_rpipico_v1", "grove_base_xiao_v1"]
)
def test_pwm_and_adc_are_on_the_same_pins_as_gpio(name: str, tmp_path) -> None:
    exposed = _exposed(name, tmp_path)
    assert exposed
    for socket_name, socket in exposed.items():
        gpio = _targets(socket.gpio_map)
        # The bus pins of the Pico have PWM, too.
        digital = ("grove_d", "grove_uart", "grove_i2c") if "rpipico" in name else "grove_d"
        pwm = gpio if "xiao" in name or socket_name.startswith(digital) else {}
        adc = gpio if "xiao" in name or socket_name.startswith("grove_a") else {}
        assert _targets(socket.pwm_map) == pwm, socket_name
        assert _targets(socket.adc_map) == adc, socket_name


@pytest.mark.parametrize(
    "name, count", [("grove_base_v1", 4), ("grove_base_v2", 4), ("grove_base_xiao_v1", 2)]
)
def test_the_i2c_sockets_are_wired_in_parallel(name: str, count: int, tmp_path) -> None:
    exposed = _exposed(name, tmp_path)
    sockets = [exposed[f"grove_i2c_{n}"] for n in range(1, count + 1)]
    for socket in sockets:
        assert socket.gpio_map == sockets[0].gpio_map
        assert set(socket.buses) == {"i2c"}


def test_the_wires_of_the_pico_shield_lead_to_the_right_buses(tmp_path) -> None:
    types, _deps = load_types(
        connector_dirs=[str(REPO_ROOT / "dts" / "bindings" / "connectors")],
        header_dirs=[str(REPO_ROOT / "include")],
    )
    pico = types["rpipico-r3"]
    names = [name for name in pico.bus_positions if name.startswith(("i2c", "uart"))]
    parent = BoardSocket(
        label="pico",
        path="/pico",
        type_name="rpipico-r3",
        gpio_map={pin: ("gpio0", pin, 0) for pin in range(23)},
        buses={name: BusRef(label=name, path=f"/{name}") for name in names},
    )
    found = {}
    for name, exposed in _exposed("grove_base_rpipico_v1", tmp_path).items():
        if exposed.buses:
            parents = {slot: parent for slot, _pos, _flags in exposed.gpio_map.values()}
            socket, diags, _scopes = compose_socket(name, "base", exposed, parents, None, types)
            assert diags == []
            found[name] = {kind: bus.label for kind, bus in socket.buses.items()}
    assert found == {
        "grove_uart0": {"uart": "uart-d0"},
        "grove_uart1": {"uart": "uart-d4"},
        "grove_i2c0": {"i2c": "i2c-d8"},
        "grove_i2c1": {"i2c": "i2c-d6"},
    }


def test_the_buses_of_the_xiao_shield_are_on_the_wires_of_their_sockets(tmp_path) -> None:
    types, _deps = load_types(
        connector_dirs=[str(REPO_ROOT / "dts" / "bindings" / "connectors")],
        header_dirs=[str(REPO_ROOT / "include")],
    )
    xiao = types["xiao"]
    found = {}
    for name, socket in _exposed("grove_base_xiao_v1", tmp_path).items():
        for kind in socket.buses:
            found[name] = kind
            wires = {pos for _slot, pos, _flags in socket.gpio_map.values()}
            assert wires == set(xiao.bus_positions[kind]), name
    assert found == {"grove_uart": "uart", "grove_i2c_1": "i2c", "grove_i2c_2": "i2c"}
