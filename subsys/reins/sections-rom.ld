/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/linker/iterable_sections.h>

ITERABLE_SECTION_ROM(reins_action, Z_LINK_ITERABLE_SUBALIGN)
ITERABLE_SECTION_ROM(reins_app, Z_LINK_ITERABLE_SUBALIGN)
ITERABLE_SECTION_ROM(reins_page, Z_LINK_ITERABLE_SUBALIGN)
ITERABLE_SECTION_ROM(reins_startup, Z_LINK_ITERABLE_SUBALIGN)
ITERABLE_SECTION_ROM(reins_text, Z_LINK_ITERABLE_SUBALIGN)
