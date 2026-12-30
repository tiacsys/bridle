/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The status bar of Bridle. From the start to the end: the control, the title, and the
 * items, of which the most important one is the last. Control and title are in one area
 * that takes all the space between, so that a finger can hit it.
 *
 * All widgets are created at the beginning, and their texts are in static memory. So
 * the bar keeps no more widget memory later, and nothing can fail during a page change.
 */

#include <errno.h>
#include <stdbool.h>
#include <string.h>

#include <zephyr/sys/iterable_sections.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_status_bar.h>
#include <reins_icons.h>

#include "../reins_lvgl_internal.h"
#include "reins_internal.h"

/* More widget memory than one part needs. The test suite "status_bar" checks this. */
#define PART_SIZE (sizeof(void *) > 4 ? 1280 : 768)

/* If there are many items, the title still gets this part of the width, in percent. */
#define TITLE_MIN 40

/* A longer title does not fit on any display, in bytes */
#define TITLE_SIZE 96

#define DOTS "..."

static lv_obj_t *area;
static lv_obj_t *control;
static lv_obj_t *title;
static char title_text[TITLE_SIZE];
static bool title_has_dots;

static int32_t width_of(const lv_obj_t *label, const char *text)
{
	lv_point_t size;

	lv_text_get_size(&size, text, lv_obj_get_style_text_font(label, LV_PART_MAIN), 0, 0,
			 LV_COORD_MAX, LV_TEXT_FLAG_NONE);

	return size.x;
}

/* LVGL can do this, too, but only with a text in widget memory. */
static void set_title(const char *text, int32_t width)
{
	size_t length = strlen(text);

	title_has_dots = length >= sizeof(title_text) || width_of(title, text) > width;
	if (!title_has_dots) {
		strcpy(title_text, text);
	} else {
		length = MIN(length, sizeof(title_text) - sizeof(DOTS));
		do {
			/* Do not cut a character of several bytes into pieces. */
			while (length > 0 && ((uint8_t)text[length] & 0xc0) == 0x80) {
				length--;
			}
			memcpy(title_text, text, length);
			strcpy(&title_text[length], DOTS);
		} while (width_of(title, title_text) > width && length-- > 0);
	}
	lv_label_set_text_static(title, title_text);
}

static void clicked(lv_event_t *event)
{
	ARG_UNUSED(event);

	reins_core_trigger(reins_status_bar_control());
}

static lv_obj_t *add_label(lv_obj_t *parent, const char *id)
{
	lv_obj_t *label = lv_label_create(parent);

	if (label != NULL) {
		lv_label_set_text_static(label, "");
		reins_lvgl_set_id(label, id);
	}

	return label;
}

static bool add_control(void)
{
	bool home = reins_status_bar_control() == REINS_ACTION_HOME;
	lv_obj_t *symbol;

	/* A button, so that the shell commands report one. The touch goes to the area. */
	control = lv_button_create(area);
	if (control == NULL) {
		return false;
	}
	lv_group_remove_obj(control);
	lv_obj_remove_style_all(control);
	lv_obj_set_clickable(control, false);
	lv_obj_set_size(control, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
	reins_lvgl_set_id(control, home ? "status-home" : "status-back");

	symbol = lv_image_create(control);
	if (symbol == NULL) {
		return false;
	}
	if (IS_ENABLED(CONFIG_REINS_ICONS)) {
		reins_lvgl_set_icon(symbol, home ? &symbol_home : &symbol_chevron_left,
				    REINS_ICON_SMALL);
	} else {
		/* The fonts of LVGL have these, other fonts may not. */
		lv_image_set_src(symbol, home ? LV_SYMBOL_HOME : LV_SYMBOL_LEFT);
	}

	return lv_obj_add_event_cb(area, clicked, LV_EVENT_CLICKED, NULL) != NULL;
}

static int bridle_create(lv_obj_t *bar)
{
	int32_t gap = reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL);
	int items;

	STRUCT_SECTION_COUNT(reins_status_item, &items);
	if (!reins_lvgl_has_memory((3 + items) * PART_SIZE)) {
		return -ENOMEM;
	}

	lv_obj_set_style_bg_color(bar, reins_lvgl_color(REINS_LVGL_COLOR_SURFACE), 0);
	lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
	lv_obj_set_style_text_color(bar, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), 0);
	lv_obj_set_style_pad_right(bar, gap, 0);
	lv_obj_set_flex_flow(bar, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(bar, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

	area = lv_obj_create(bar);
	if (area == NULL) {
		return -ENOMEM;
	}
	lv_obj_remove_style_all(area);
	lv_obj_set_scrollable(area, false);
	lv_obj_set_height(area, LV_PCT(100));
	lv_obj_set_flex_grow(area, 1);
	lv_obj_set_style_pad_left(area, gap, 0);
	lv_obj_set_style_pad_column(area, gap, 0);
	lv_obj_set_flex_flow(area, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(area, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
			      LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_bg_color(area, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), LV_STATE_PRESSED);
	lv_obj_set_style_bg_opa(area, LV_OPA_20, LV_STATE_PRESSED);

	control = NULL;
	if (reins_status_bar_control() != 0 && !add_control()) {
		return -ENOMEM;
	}
	title = add_label(area, "status-title");
	if (title == NULL) {
		return -ENOMEM;
	}

	for (const struct reins_status_item *item = reins_status_item_next(NULL); item != NULL;
	     item = reins_status_item_next(item)) {
		lv_obj_t *label = add_label(bar, item->id);

		if (label == NULL) {
			return -ENOMEM;
		}
		lv_obj_set_style_text_color(label, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED),
					    0);
		lv_obj_set_style_pad_left(label, gap, 0);
		/* In front of the more important ones, but after the area */
		lv_obj_move_to_index(label, 1);
	}

	return 0;
}

static void bridle_show(lv_obj_t *bar, const struct reins_status *status)
{
	int32_t gap = reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL);
	bool fits = true;
	int32_t index = -1;
	int32_t space;
	int32_t title_min;

	lv_obj_set_clickable(area, status->control != 0);
	if (control != NULL) {
		lv_obj_set_hidden(control, status->control == 0);
	}
	lv_obj_update_layout(bar);

	space = lv_obj_get_content_width(bar) - gap;
	if (status->control != 0) {
		space -= lv_obj_get_width(control) + gap;
	}
	title_min = MIN(width_of(title, status->title), space * TITLE_MIN / 100);

	/* The first item that does not fit also hides those that are less important. */
	for (const struct reins_status_item *item = reins_status_item_next(NULL); item != NULL;
	     item = reins_status_item_next(item)) {
		lv_obj_t *label = lv_obj_get_child(bar, index--);
		const char *text = item->text();
		bool empty = text == NULL || text[0] == '\0';
		int32_t width = empty ? 0 : gap + width_of(label, text);

		fits = fits && width <= space - title_min;
		if (fits) {
			space -= width;
		}
		/* A hidden label must not keep a text that is not valid any more. */
		lv_label_set_text_static(label, fits && !empty ? text : "");
		lv_obj_set_hidden(label, !fits || empty);
	}

	set_title(status->title, space);
}

static bool bridle_has_shortened(const lv_obj_t *label)
{
	return label == title && title_has_dots;
}

const struct reins_lvgl_status_bar reins_lvgl_status_bar = {
	.create = bridle_create,
	.show = bridle_show,
	.has_shortened = bridle_has_shortened,
};
