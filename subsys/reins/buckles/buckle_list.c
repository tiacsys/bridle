/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/logging/log.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/navigation.h>

#include "buckles_internal.h"

LOG_MODULE_DECLARE(buckles, CONFIG_BUCKLES_LOG_LEVEL);

/* Width of most icons, in pixels */
#define ICON_SIZE 24

/* What a row consists of, in this order: icon (optional), title, value (optional) */

static void open_page(lv_event_t *event)
{
	const char *page = lv_event_get_user_data(event);
	int ret = reins_open(page, NULL, 0);

	if (ret != 0) {
		LOG_ERR("The row does not open %s (%d)", page, ret);
	}
}

static lv_obj_t *find_value(const lv_obj_t *row)
{
	bool has_icon = lv_obj_check_type(lv_obj_get_child(row, 0), &lv_image_class);

	return lv_obj_get_child(row, has_icon ? 2 : 1);
}

static lv_obj_t *add_value(lv_obj_t *row, const char *text)
{
	lv_obj_t *value = buckles_line(row, text);

	if (value != NULL) {
		/* Leave at least half of the row for the title. */
		lv_obj_set_style_max_width(value, LV_PCT(50), 0);
		lv_obj_set_style_text_color(value, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED),
					    0);
	}

	return value;
}

static bool add_content(lv_obj_t *obj, const struct buckle_row *row)
{
	/* Without CONFIG_REINS_ICONS, the icon has no picture. */
	bool has_icon_id =
		row->icon_id != NULL && reins_lvgl_icon(row->icon_id, REINS_ICON_SMALL) != NULL;
	lv_obj_t *title;
	lv_obj_t *value;

	if (row->icon != NULL || has_icon_id) {
		lv_obj_t *icon = lv_image_create(obj);

		if (icon == NULL) {
			return false;
		}
		if (has_icon_id) {
			reins_lvgl_set_icon(icon, row->icon_id, REINS_ICON_SMALL);
		} else {
			lv_image_set_src(icon, row->icon);
		}
		/* Symbols have different widths, but the titles should start at the same place. */
		lv_obj_set_style_min_width(icon, ICON_SIZE, 0);
	}

	title = buckles_line(obj, buckles_string(row->title, row->title_id));
	if (title == NULL) {
		return false;
	}
	lv_obj_set_flex_grow(title, 1);
	if (row->title_id != NULL) {
		reins_lvgl_set_text(title, row->title_id);
	}

	if (row->value != NULL || row->value_id != NULL) {
		value = add_value(obj, buckles_string(row->value, row->value_id));
		if (value == NULL) {
			return false;
		}
		if (row->value_id != NULL) {
			reins_lvgl_set_text(value, row->value_id);
		}
	}
	if (row->page != NULL &&
	    lv_obj_add_event_cb(obj, open_page, LV_EVENT_CLICKED, (void *)row->page) == NULL) {
		return false;
	}

	return row->clicked == NULL ||
	       lv_obj_add_event_cb(obj, row->clicked, LV_EVENT_CLICKED, row->user_data) != NULL;
}

lv_obj_t *buckle_list_create(lv_obj_t *parent, const char *id)
{
	int32_t space = reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL);
	lv_obj_t *list = buckles_container(parent, id);

	if (list == NULL) {
		return NULL;
	}

	lv_obj_set_size(list, LV_PCT(100), LV_PCT(100));
	lv_obj_set_style_pad_all(list, space, 0);
	lv_obj_set_style_pad_row(list, space, 0);
	lv_obj_set_flex_flow(list, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_scroll_dir(list, LV_DIR_VER);

	return list;
}

lv_obj_t *buckle_list_add(lv_obj_t *list, const struct buckle_row *row)
{
	int32_t space = reins_lvgl_spacing(REINS_LVGL_SPACING_LARGE);
	const char *title = buckles_string(row->title, row->title_id);
	const char *value = buckles_string(row->value, row->value_id);
	size_t texts = strlen(title) + (value != NULL ? strlen(value) : 0);
	lv_obj_t *obj;

	if (!reins_lvgl_has_memory(BUCKLES_PART_SIZE + texts)) {
		return NULL;
	}

	obj = lv_button_create(list);
	if (obj == NULL) {
		return NULL;
	}

	lv_obj_set_size(obj, LV_PCT(100), BUCKLES_TOUCH_SIZE);
	lv_obj_set_flex_flow(obj, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(obj, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_hor(obj, space, 0);
	lv_obj_set_style_pad_ver(obj, 0, 0);
	lv_obj_set_style_pad_column(obj, space, 0);
	/* A row is a button, but it should not stand out like one. */
	lv_obj_set_style_bg_color(obj, reins_lvgl_color(REINS_LVGL_COLOR_SURFACE), 0);
	lv_obj_set_style_text_color(obj, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), 0);
	lv_obj_set_style_shadow_width(obj, 0, 0);
	reins_lvgl_set_id(obj, row->id);

	if (!add_content(obj, row)) {
		lv_obj_delete(obj);
		return NULL;
	}

	return obj;
}

int buckle_list_set_value(lv_obj_t *row, const char *value)
{
	lv_obj_t *label = find_value(row);

	if (value == NULL) {
		if (label != NULL) {
			lv_obj_delete(label);
		}
		return 0;
	}

	if (label == NULL) {
		if (!reins_lvgl_has_memory(BUCKLES_PART_SIZE + strlen(value))) {
			return -ENOMEM;
		}
		return add_value(row, value) != NULL ? 0 : -ENOMEM;
	}

	/* LVGL would delete the old text first. */
	if (!reins_lvgl_has_memory(strlen(value) + 1)) {
		return -ENOMEM;
	}
	/* This string is not a text that follows the language. */
	reins_lvgl_set_text(label, NULL);
	lv_label_set_text(label, value);

	return 0;
}

int buckle_list_set_value_id(lv_obj_t *row, const struct reins_text *value)
{
	int ret = buckle_list_set_value(row, reins_text(value));

	if (ret == 0) {
		reins_lvgl_set_text(find_value(row), value);
	}

	return ret;
}
