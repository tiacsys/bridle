/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * Position indices for the 3-cell PWM feature's own synthetic connector
 * type (socket,three-cell-pwm-nexus, see test_three_cell_pwm.py).
 * Not a copy of any real connector header under
 * include/dt-bindings/connector -- no real board or shield ever
 * references these names. Every fixture in this tree claims raw literal
 * indices directly (0/1) rather than these macros, so this header
 * exists only because ctypes_registry.load_types unconditionally opens
 * dt-bindings/connector/<type>.h for every registered type -- the same
 * reason fixture-analog-nexus.h exists.
 */
#ifndef DT_BINDINGS_CONNECTOR_THREE_CELL_PWM_NEXUS_H_
#define DT_BINDINGS_CONNECTOR_THREE_CELL_PWM_NEXUS_H_

#define THREE_CELL_PWM_SIG0   0
#define THREE_CELL_PWM_SIG1   1

#endif
