/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * One page for each layout. Here the user can operate the widgets, also the slider.
 */

#include <errno.h>
#include <stdbool.h>

#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>
#include <reins_icons.h>

#include "gallery.h"

#define STEP 10

REINS_TEXT_DEFINE(gallery_list, "List layout");
REINS_TEXT_DEFINE(gallery_row, "Row");
REINS_TEXT_DEFINE(gallery_row_value, "Row with value");
REINS_TEXT_DEFINE(gallery_row_symbol, "Row with symbol");
REINS_TEXT_DEFINE(gallery_row_icon, "Row with icon");
REINS_TEXT_DEFINE(gallery_row_disabled, "Disabled row");
REINS_TEXT_DEFINE(gallery_row_on, "On", "value in a row of a list, short");
REINS_TEXT_DEFINE(gallery_content, "Content layout");
REINS_TEXT_DEFINE(gallery_content_text, "Free space, with buttons below it.");
REINS_TEXT_DEFINE(gallery_less, "Less");
REINS_TEXT_DEFINE(gallery_more, "More");
REINS_TEXT_DEFINE(gallery_plain, "Plain layout");
REINS_TEXT_DEFINE(gallery_plain_text, "Nothing but free space. The line shows its edge.");

/*
 * List
 */

static int list_open(struct reins_page_context *ctx)
{
	const struct buckle_row rows[] = {
		{.id = "row", .title_id = &gallery_row},
		{
			.id = "row-value",
			.title_id = &gallery_row_value,
			.value_id = &gallery_row_on,
		},
		{
			.id = "row-symbol",
			.title_id = &gallery_row_symbol,
			.icon_id = &symbol_notifications,
		},
		{
			.id = "row-icon",
			.title_id = &gallery_row_icon,
			.icon_id = &icon_lightbulb,
		},
		{.id = "row-disabled", .title_id = &gallery_row_disabled},
	};
	lv_obj_t *list = reins_layout_list(ctx);
	lv_obj_t *last = NULL;

	if (list == NULL) {
		return -ENOMEM;
	}

	ARRAY_FOR_EACH_PTR(rows, row) {
		last = buckle_list_add(list, row);
		if (last == NULL) {
			return -ENOMEM;
		}
	}
	lv_obj_set_disabled(last, true);

	return 0;
}

/*
 * Content with buttons
 */

struct content_page {
	lv_obj_t *slider;
};

static void change(lv_event_t *event, int32_t step)
{
	const struct content_page *page = lv_event_get_user_data(event);

	lv_slider_set_value(page->slider, lv_slider_get_value(page->slider) + step, LV_ANIM_OFF);
}

static void less(lv_event_t *event)
{
	change(event, -STEP);
}

static void more(lv_event_t *event)
{
	change(event, STEP);
}

/* A text that uses the whole width, with as many lines as it needs */
static bool add_text(lv_obj_t *content, const char *id, const struct reins_text *text)
{
	lv_obj_t *label;

	if (!reins_lvgl_has_memory(GALLERY_PART_SIZE)) {
		return false;
	}

	label = lv_label_create(content);
	if (label == NULL) {
		return false;
	}
	reins_lvgl_set_text(label, text);
	lv_obj_set_width(label, LV_PCT(90));
	lv_obj_set_style_text_align(label, LV_TEXT_ALIGN_CENTER, 0);
	reins_lvgl_set_id(label, id);

	return true;
}

static void center(lv_obj_t *content)
{
	lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(content, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
			      LV_FLEX_ALIGN_CENTER);
}

static int content_open(struct reins_page_context *ctx)
{
	struct content_page *page = ctx->state;
	const struct buckle_button buttons[] = {
		{
			.id = "less",
			.title_id = &gallery_less,
			.clicked = less,
			.user_data = page,
		},
		{
			.id = "more",
			.title_id = &gallery_more,
			.clicked = more,
			.user_data = page,
		},
	};
	lv_obj_t *content = reins_layout_content(ctx, buttons, ARRAY_SIZE(buttons));

	if (content == NULL || !add_text(content, "content-text", &gallery_content_text) ||
	    !reins_lvgl_has_memory(GALLERY_PART_SIZE)) {
		return -ENOMEM;
	}
	center(content);

	page->slider = lv_slider_create(content);
	if (page->slider == NULL) {
		return -ENOMEM;
	}
	lv_obj_set_width(page->slider, LV_PCT(80));
	lv_slider_set_value(page->slider, 50, LV_ANIM_OFF);
	reins_lvgl_set_id(page->slider, "slider");

	return 0;
}

/*
 * Plain
 */

static int plain_open(struct reins_page_context *ctx)
{
	lv_obj_t *content = reins_layout_plain(ctx);

	if (content == NULL || !add_text(content, "plain-text", &gallery_plain_text)) {
		return -ENOMEM;
	}
	center(content);
	lv_obj_set_style_border_color(content, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY), 0);
	lv_obj_set_style_border_width(content, 1, 0);

	return 0;
}

REINS_PAGE_DEFINE(gallery, list, &gallery_list, struct reins_no_state, .open = list_open);
REINS_PAGE_DEFINE(gallery, content, &gallery_content, struct content_page, .open = content_open);
REINS_PAGE_DEFINE(gallery, plain, &gallery_plain, struct reins_no_state, .open = plain_open);
