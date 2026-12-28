/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* What all components have in common. */

#include <zephyr/logging/log.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>

#include "buckles_internal.h"

LOG_MODULE_REGISTER(buckles, CONFIG_BUCKLES_LOG_LEVEL);

bool buckles_has_memory(size_t size)
{
	void *memory = lv_malloc(size);

	if (memory == NULL) {
		LOG_ERR("Not enough widget memory, increase CONFIG_LV_Z_MEM_POOL_SIZE");
		return false;
	}
	lv_free(memory);

	return true;
}

lv_obj_t *buckles_container(lv_obj_t *parent, const char *id)
{
	lv_obj_t *obj;

	if (!buckles_has_memory(BUCKLES_PART_SIZE)) {
		return NULL;
	}

	obj = lv_obj_create(parent);
	if (obj == NULL) {
		return NULL;
	}

	/* The rest comes from the theme, for example the scrollbar. */
	lv_obj_set_style_bg_opa(obj, LV_OPA_TRANSP, 0);
	lv_obj_set_style_border_width(obj, 0, 0);
	lv_obj_set_style_radius(obj, 0, 0);
	lv_obj_set_style_pad_all(obj, 0, 0);
	reins_lvgl_set_id(obj, id);

	return obj;
}

lv_obj_t *buckles_line(lv_obj_t *parent, const char *text)
{
	lv_obj_t *label = lv_label_create(parent);

	if (label == NULL) {
		return NULL;
	}

	lv_label_set_text(label, text);
	lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
	/* With a variable height, the text would get a second line instead of dots. */
	lv_obj_set_height(label, lv_font_get_line_height(reins_lvgl_font(REINS_LVGL_FONT_NORMAL)));

	return label;
}
