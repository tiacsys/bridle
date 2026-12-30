/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * Position indices for the carrier PWM/ADC pass-through feature's own
 * synthetic connector type (socket,fixture-analog-nexus,
 * test_carrier_analog_passthrough.py). Not a copy of any real
 * connector header under include/dt-bindings/connector -- no real board
 * or shield ever references these names. Every fixture in this tree
 * claims raw literal indices directly (0/1) rather than these macros, so
 * this header exists only because ctypes_registry.load_types
 * unconditionally opens dt-bindings/connector/<type>.h for every
 * registered type -- the same reason fixture-mp-spi.h exists with no
 * claimable positions at all.
 */
#ifndef DT_BINDINGS_CONNECTOR_FIXTURE_ANALOG_NEXUS_H_
#define DT_BINDINGS_CONNECTOR_FIXTURE_ANALOG_NEXUS_H_

#define FIXTURE_ANALOG_SIG0   0
#define FIXTURE_ANALOG_SIG1   1

#endif
