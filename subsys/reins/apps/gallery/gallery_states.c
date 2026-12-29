/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The widgets that a theme styles, and the components of Buckles, in each state. The states
 * are fixed, so the user does not have to press anything to see them.
 */

#include <errno.h>
#include <stdbool.h>

#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/button_bar.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "gallery.h"

#define FOCUSED (LV_STATE_FOCUSED | LV_STATE_FOCUS_KEY)

REINS_TEXT_DEFINE(gallery_widgets, "Widgets");
REINS_TEXT_DEFINE(gallery_buckles, "Buckles", "name of the component library, not translated");
REINS_TEXT_DEFINE(gallery_normal, "Normal", "state of a widget, short");
REINS_TEXT_DEFINE(gallery_focused, "Focused", "state of a widget, short");
REINS_TEXT_DEFINE(gallery_edited, "Edited", "state of a widget, short");
REINS_TEXT_DEFINE(gallery_pressed, "Pressed", "state of a widget, short");
REINS_TEXT_DEFINE(gallery_disabled, "Disabled", "state of a widget, short");
REINS_TEXT_DEFINE(gallery_button, "OK", "text of a button, very short");
REINS_TEXT_DEFINE(gallery_value, "Value", "value in a row of a list, short");

/* In this order on the page. Only a widget with a value can be edited, so not a button. */
static const struct state {
	const struct reins_text *name;
	lv_state_t state;
	const char *slider_id;
	const char *button_id;
	const char *row_id;
	const char *bar_button_id;
} states[] = {
	{&gallery_normal, LV_STATE_DEFAULT, "slider-normal", "button-normal", "row-normal",
	 "bar-normal"},
	{&gallery_focused, FOCUSED, "slider-focused", "button-focused", "row-focused",
	 "bar-focused"},
	{&gallery_edited, FOCUSED | LV_STATE_EDITED, "slider-edited"},
	{&gallery_pressed, LV_STATE_PRESSED, "slider-pressed", "button-pressed", "row-pressed",
	 "bar-pressed"},
	{&gallery_disabled, LV_STATE_DISABLED, "slider-disabled", "button-disabled", "row-disabled",
	 "bar-disabled"},
};

/* A touch goes to the page behind the widget, which can scroll. */
static void fix_state(lv_obj_t *obj, lv_state_t state)
{
	lv_obj_set_clickable(obj, false);
	lv_obj_add_state(obj, state);
}

/*
 * LVGL adds new widgets to the default group. Without one, the user cannot move the focus to
 * them, and their states never change.
 *
 * But then a device with keys cannot scroll the page. So the parts between these widgets can
 * have the focus, such as the names of the states. They look the same with it.
 */
static int add_fixed(lv_obj_t *content, bool (*add)(lv_obj_t *content))
{
	lv_group_t *group = lv_group_get_default();
	bool complete;

	lv_group_set_default(NULL);
	complete = add(content);
	lv_group_set_default(group);

	if (!complete || !reins_lvgl_has_memory(GALLERY_PART_SIZE)) {
		return -ENOMEM;
	}

	for (uint32_t i = 0; i < lv_obj_get_child_count(content); i++) {
		lv_obj_t *obj = lv_obj_get_child(content, i);

		if (!lv_obj_is_group_def(obj)) {
			lv_group_add_obj(group, obj);
			lv_obj_set_scroll_on_focus(obj, true);
		}
	}

	return 0;
}

/*
 * Widgets: one line for each state, with its name, a slider and a button
 */

static lv_obj_t *add_label(lv_obj_t *parent, const char *text)
{
	lv_obj_t *label = lv_label_create(parent);

	if (label != NULL) {
		lv_label_set_text(label, text);
	}

	return label;
}

static bool add_widgets(lv_obj_t *content)
{
	int32_t small = reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL);
	int32_t height =
		lv_font_get_line_height(reins_lvgl_font(REINS_LVGL_FONT_NORMAL)) + 2 * small;

	ARRAY_FOR_EACH_PTR(states, state) {
		lv_obj_t *label;
		lv_obj_t *slider;
		lv_obj_t *button;

		if (!reins_lvgl_has_memory(GALLERY_PART_SIZE)) {
			return false;
		}

		label = add_label(content, reins_text(state->name));
		slider = lv_slider_create(content);
		if (label == NULL || slider == NULL) {
			return false;
		}
		lv_obj_set_flex_in_new_track(label, true);
		lv_obj_set_width(label, LV_PCT(31));
		lv_obj_set_style_text_font(label, reins_lvgl_font(REINS_LVGL_FONT_SMALL), 0);

		lv_obj_set_width(slider, LV_PCT(27));
		lv_slider_set_value(slider, 50, LV_ANIM_OFF);
		reins_lvgl_set_id(slider, state->slider_id);
		fix_state(slider, state->state);

		if (state->button_id == NULL) {
			continue;
		}
		if (!reins_lvgl_has_memory(GALLERY_PART_SIZE)) {
			return false;
		}
		button = lv_button_create(content);
		if (button == NULL) {
			return false;
		}
		/* Lower than a button for a finger, so that all states are visible at once. */
		lv_obj_set_size(button, LV_PCT(25), height);
		lv_obj_set_style_pad_all(button, 0, 0);
		reins_lvgl_set_id(button, state->button_id);
		fix_state(button, state->state);

		label = add_label(button, reins_text(&gallery_button));
		if (label == NULL) {
			return false;
		}
		lv_obj_center(label);
	}

	return true;
}

static int widgets_open(struct reins_page_context *ctx)
{
	int32_t space = reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL);
	lv_obj_t *content = reins_layout_content(ctx, NULL, 0);

	if (content == NULL) {
		return -ENOMEM;
	}

	lv_obj_set_flex_flow(content, LV_FLEX_FLOW_ROW_WRAP);
	lv_obj_set_flex_align(content, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
			      LV_FLEX_ALIGN_START);
	lv_obj_set_style_pad_row(content, space, 0);
	/* Two frames are next to each other. */
	lv_obj_set_style_pad_column(content, 2 * space, 0);

	return add_fixed(content, add_widgets);
}

/*
 * Buckles: a list and bars with buttons
 */

static void do_nothing(lv_event_t *event)
{
	ARG_UNUSED(event);
}

static bool add_list(lv_obj_t *content)
{
	lv_obj_t *list = buckle_list_create(content, NULL);

	if (list == NULL) {
		return false;
	}
	/* The page scrolls, and not the list. The bar below it has a space of its own. */
	lv_obj_set_height(list, LV_SIZE_CONTENT);
	lv_obj_set_style_pad_bottom(list, 0, 0);

	ARRAY_FOR_EACH_PTR(states, state) {
		const struct buckle_row description = {
			.id = state->row_id,
			.title = reins_text(state->name),
			.icon = LV_SYMBOL_BELL,
			.value = reins_text(&gallery_value),
		};
		lv_obj_t *row;

		if (state->row_id == NULL) {
			continue;
		}
		row = buckle_list_add(list, &description);
		if (row == NULL) {
			return false;
		}
		fix_state(row, state->state);
	}

	return true;
}

/* The button that leads back looks different, so both have the state. */
static bool add_bar(lv_obj_t *content, const struct state *state)
{
	const struct buckle_button button = {
		.title = reins_text(state->name),
		.clicked = do_nothing,
	};
	const struct buckle_button_bar description = {
		.buttons = &button,
		.count = 1,
		.back = do_nothing,
	};
	lv_obj_t *bar = buckle_button_bar_create(content, &description);

	if (bar == NULL) {
		return false;
	}

	/* Two frames are next to each other. */
	lv_obj_set_style_pad_column(bar, 2 * reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL), 0);

	for (uint32_t i = 0; i < lv_obj_get_child_count(bar); i++) {
		/* The id would be the one of the real button that leads back. */
		reins_lvgl_set_id(lv_obj_get_child(bar, i), NULL);
		fix_state(lv_obj_get_child(bar, i), state->state);
	}
	reins_lvgl_set_id(lv_obj_get_child(bar, 1), state->bar_button_id);

	return true;
}

static bool add_buckles(lv_obj_t *content)
{
	if (!add_list(content)) {
		return false;
	}

	ARRAY_FOR_EACH_PTR(states, state) {
		if (state->bar_button_id != NULL && !add_bar(content, state)) {
			return false;
		}
	}

	return true;
}

static int buckles_open(struct reins_page_context *ctx)
{
	lv_obj_t *content = reins_layout_plain(ctx);

	if (content == NULL) {
		return -ENOMEM;
	}

	lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);

	return add_fixed(content, add_buckles);
}

REINS_PAGE_DEFINE(gallery, widgets, &gallery_widgets, struct reins_no_state, .open = widgets_open);
REINS_PAGE_DEFINE(gallery, buckles, &gallery_buckles, struct reins_no_state, .open = buckles_open);
