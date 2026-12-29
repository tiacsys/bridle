/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Moves bars to their new value. */

#include <lvgl.h>

#include "reins_lvgl_internal.h"

void reins_lvgl_glide_add(lv_obj_t *obj)
{
	ARG_UNUSED(obj);
}

bool reins_lvgl_is_gliding(const lv_obj_t *obj)
{
	ARG_UNUSED(obj);

	return false;
}
