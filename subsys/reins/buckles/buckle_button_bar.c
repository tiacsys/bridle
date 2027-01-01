/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/logging/log.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/button_bar.h>
#include <reins_icons.h>

#include "buckles_internal.h"

LOG_MODULE_DECLARE(buckles, CONFIG_BUCKLES_LOG_LEVEL);

static lv_obj_t *add_button(lv_obj_t *bar, const char *id, lv_event_cb_t clicked, void *user_data)
{
	int32_t space = reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL);
	lv_obj_t *button = lv_button_create(bar);

	if (button == NULL) {
		return NULL;
	}

	lv_obj_set_height(button, BUCKLES_TOUCH_SIZE);
	lv_obj_set_style_pad_hor(button, space, 0);
	lv_obj_set_style_pad_ver(button, 0, 0);
	lv_obj_set_style_shadow_width(button, 0, 0);
	reins_lvgl_set_id(button, id);

	return lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, user_data) != NULL ? button
											 : NULL;
}

static bool add_back(lv_obj_t *bar, lv_event_cb_t clicked)
{
	lv_obj_t *button;
	lv_obj_t *arrow;

	if (!reins_lvgl_has_memory(BUCKLES_PART_SIZE)) {
		return false;
	}

	button = add_button(bar, "back", clicked, NULL);
	if (button == NULL) {
		return false;
	}
	lv_obj_set_width(button, BUCKLES_TOUCH_SIZE);
	/* The other buttons are more important. */
	lv_obj_set_style_bg_color(button, reins_lvgl_color(REINS_LVGL_COLOR_SURFACE), 0);
	lv_obj_set_style_text_color(button, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), 0);

	/* An image and not a label, because this is not the text of the button. */
	arrow = lv_image_create(button);
	if (arrow == NULL) {
		return false;
	}
	if (IS_ENABLED(CONFIG_REINS_ICONS)) {
		reins_lvgl_set_icon(arrow, &symbol_chevron_left, REINS_ICON_SMALL);
	} else {
		lv_image_set_src(arrow, LV_SYMBOL_LEFT);
	}
	lv_obj_center(arrow);

	return true;
}

static bool add_action(lv_obj_t *bar, const struct buckle_button *button)
{
	lv_obj_t *obj;
	const char *string = buckles_string(button->title, button->title_id);
	lv_obj_t *title;

	if (!reins_lvgl_has_memory(BUCKLES_PART_SIZE + strlen(string))) {
		return false;
	}

	obj = add_button(bar, button->id, button->clicked, button->user_data);
	if (obj == NULL) {
		return false;
	}
	lv_obj_set_flex_grow(obj, 1);

	title = buckles_line(obj, string);
	if (title == NULL) {
		return false;
	}
	if (button->title_id != NULL) {
		reins_lvgl_set_text(title, button->title_id);
	}
	lv_obj_set_width(title, LV_PCT(100));
	lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
	lv_obj_center(title);

	return true;
}

lv_obj_t *buckle_button_bar_create(lv_obj_t *parent, const struct buckle_button_bar *bar)
{
	int32_t space = reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL);
	lv_obj_t *obj;
	bool complete;

	if (bar->count > BUCKLE_BUTTON_BAR_MAX) {
		LOG_ERR("%zu buttons are too many for a bar", bar->count);
		return NULL;
	}

	obj = buckles_container(parent, bar->id);
	if (obj == NULL) {
		return NULL;
	}

	lv_obj_set_size(obj, LV_PCT(100), LV_SIZE_CONTENT);
	lv_obj_set_style_pad_all(obj, space, 0);
	lv_obj_set_style_pad_column(obj, space, 0);
	lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_ROW);
	lv_obj_set_scrollable(obj, false);

	complete = bar->back == NULL || add_back(obj, bar->back);
	for (size_t i = 0; complete && i < bar->count; i++) {
		complete = add_action(obj, &bar->buttons[i]);
	}

	if (!complete) {
		lv_obj_delete(obj);
		return NULL;
	}

	return obj;
}
