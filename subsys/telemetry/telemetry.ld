/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/linker/iterable_sections.h>

ITERABLE_SECTION_ROM(telemetry_group, 4)
ITERABLE_SECTION_ROM(telemetry_state, 4)
ITERABLE_SECTION_ROM(telemetry_poll, 4)
