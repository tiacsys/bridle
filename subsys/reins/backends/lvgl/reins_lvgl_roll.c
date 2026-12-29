/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Moves long texts to their end and back. */

#include <lvgl.h>

#include "reins_lvgl_internal.h"

void reins_lvgl_roll_update(const struct reins_lvgl_window *window, bool focused, bool opened)
{
	ARG_UNUSED(window);
	ARG_UNUSED(focused);
	ARG_UNUSED(opened);
}

bool reins_lvgl_is_rolling(lv_obj_t *obj)
{
	ARG_UNUSED(obj);

	return false;
}

bool reins_lvgl_can_roll(const lv_obj_t *label)
{
	ARG_UNUSED(label);

	return false;
}

void reins_lvgl_swap_dots(lv_obj_t *label)
{
	ARG_UNUSED(label);
}
