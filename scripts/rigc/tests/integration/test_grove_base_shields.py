# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

"""The maps of the Grove base shields fit together.

``tests/shields/grove_base`` compares the GPIO pins of the sockets with the
Arduino header, but no board offers enough PWM and ADC to do the same for
them. This test compares each PWM and ADC row with the GPIO row of the same
signal, and the I2C connectors, which are wired in parallel, with each other.
"""

from __future__ import annotations

import sys

import pytest
from harness import REPO_ROOT, zephyr_base

sys.path.insert(0, str(REPO_ROOT / "scripts"))

from rigc.diag import SourceRef
from rigc.loader.library import load_shield_library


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


@pytest.mark.parametrize("name", ["grove_base_v1", "grove_base_v2"])
def test_pwm_and_adc_are_on_the_same_pins_as_gpio(name: str, tmp_path) -> None:
    exposed = _exposed(name, tmp_path)
    assert exposed
    for socket_name, socket in exposed.items():
        gpio = _targets(socket.gpio_map)
        pwm = gpio if socket_name.startswith("grove_d") else {}
        adc = gpio if socket_name.startswith("grove_a") else {}
        assert _targets(socket.pwm_map) == pwm, socket_name
        assert _targets(socket.adc_map) == adc, socket_name


@pytest.mark.parametrize("name", ["grove_base_v1", "grove_base_v2"])
def test_the_i2c_sockets_are_wired_in_parallel(name: str, tmp_path) -> None:
    exposed = _exposed(name, tmp_path)
    sockets = [exposed[f"grove_i2c_{n}"] for n in range(1, 5)]
    for socket in sockets:
        assert socket.gpio_map == sockets[0].gpio_map
        assert set(socket.buses) == {"i2c"}
