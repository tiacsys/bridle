/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stddef.h>

#include "oven_widgets.h"

/* Width of the mark for the target, in pixels */
#define MARK_WIDTH 4

/* Space on the left and the right side of a page, in pixels */
#define MARGIN 20

void oven_set_grid(lv_obj_t *container, const int32_t *rows)
{
	static const int32_t columns[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1),
					  LV_GRID_TEMPLATE_LAST};

	lv_obj_set_grid_dsc_array(container, columns, rows);
	lv_obj_set_grid_align(container, LV_GRID_ALIGN_START, LV_GRID_ALIGN_SPACE_EVENLY);
	lv_obj_set_style_pad_hor(container, MARGIN, 0);
	lv_obj_set_style_pad_gap(container, 0, 0);
}

void oven_put_in_row(lv_obj_t *obj, int row)
{
	lv_obj_set_grid_cell(obj, LV_GRID_ALIGN_CENTER, 0, 3, LV_GRID_ALIGN_CENTER, row, 1);
}

void oven_put_button(lv_obj_t *button, lv_grid_align_t side, int column, int row)
{
	lv_obj_set_grid_cell(button, side, column, 1, LV_GRID_ALIGN_CENTER, row, 1);
}

lv_obj_t *oven_add_label(lv_obj_t *parent, enum reins_lvgl_font_role font,
			 enum reins_lvgl_color_role color)
{
	lv_obj_t *label = lv_label_create(parent);

	if (label != NULL) {
		lv_obj_set_style_text_font(label, reins_lvgl_font(font), 0);
		lv_obj_set_style_text_color(label, reins_lvgl_color(color), 0);
	}

	return label;
}

/* A button with a text, or with a string that is the same in all languages */
static lv_obj_t *new_button(lv_obj_t *parent, const char *string, const struct reins_text *text)
{
	lv_obj_t *button = lv_button_create(parent);
	lv_obj_t *label;

	if (button == NULL) {
		return NULL;
	}

	label = lv_label_create(button);
	if (label == NULL) {
		return NULL;
	}

	if (text != NULL) {
		reins_lvgl_set_text(label, text);
	} else {
		lv_label_set_text(label, string);
	}
	lv_obj_center(label);

	return button;
}

lv_obj_t *oven_add_button(lv_obj_t *parent, const char *string, const struct reins_text *text,
			  lv_event_cb_t clicked, void *data)
{
	lv_obj_t *button = new_button(parent, string, text);

	if (button != NULL) {
		lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, data);
	}

	return button;
}

lv_obj_t *oven_add_repeat_button(lv_obj_t *parent, const char *string, lv_event_cb_t pressed,
				 void *data)
{
	lv_obj_t *button = new_button(parent, string, NULL);

	if (button != NULL) {
		/* The event CLICKED also comes at the end of a long press, so it is wrong here. */
		lv_obj_add_event_cb(button, pressed, LV_EVENT_SHORT_CLICKED, data);
		lv_obj_add_event_cb(button, pressed, LV_EVENT_LONG_PRESSED, data);
		lv_obj_add_event_cb(button, pressed, LV_EVENT_LONG_PRESSED_REPEAT, data);
	}

	return button;
}

lv_obj_t *oven_add_line(lv_obj_t *parent, lv_flex_align_t place)
{
	lv_obj_t *row = lv_obj_create(parent);

	if (row != NULL) {
		lv_obj_remove_style_all(row);
		lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
		lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
		lv_obj_set_flex_align(row, place, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
		lv_obj_set_style_pad_row(row, reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL), 0);
		/* The frame of the focus is outside of a button. */
		lv_obj_set_overflow_visible(row, true);
		lv_obj_set_scrollable(row, false);
		lv_obj_set_style_pad_column(row, reins_lvgl_spacing(REINS_LVGL_SPACING_LARGE), 0);
	}

	return row;
}

lv_obj_t *oven_add_mark(lv_obj_t *bar)
{
	lv_obj_t *mark = lv_obj_create(bar);

	if (mark != NULL) {
		lv_obj_remove_style_all(mark);
		lv_obj_set_size(mark, MARK_WIDTH, LV_PCT(100));
		lv_obj_set_style_bg_color(mark, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), 0);
		lv_obj_set_style_bg_opa(mark, LV_OPA_COVER, 0);
		/* The mark has too little contrast to the filled part, so it has a dark edge. */
		lv_obj_set_style_outline_color(mark, reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND),
					       0);
		lv_obj_set_style_outline_width(mark, 1, 0);
		/* The right side of the mark is the target, so it is still visible at the end. */
		lv_obj_set_style_translate_x(mark, -MARK_WIDTH, 0);
	}

	return mark;
}
