/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Two pages with a picture behind their content. A page only names its picture and says that it is
 * the background. Reins does the rest, whether the picture is in flash or in a file.
 */

#include <errno.h>
#include <stdbool.h>

#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>
#include <reins_assets.h>

#include "gallery.h"

REINS_TEXT_DEFINE(gallery_morning, "Morning");
REINS_TEXT_DEFINE(gallery_morning_text, "Every text is easy to read, whatever the picture shows.");
REINS_TEXT_DEFINE(gallery_evening, "Evening");
REINS_TEXT_DEFINE(gallery_evening_text, "This page has a picture of its own.");

static bool add_text(lv_obj_t *content, const struct reins_text *text,
		     enum reins_lvgl_font_role font, enum reins_lvgl_color_role color)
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
	lv_obj_set_style_text_font(label, reins_lvgl_font(font), 0);
	lv_obj_set_style_text_color(label, reins_lvgl_color(color), 0);

	return true;
}

static void open_evening(lv_event_t *event)
{
	ARG_UNUSED(event);

	reins_open("gallery/evening", NULL, 0);
}

static bool add_content(lv_obj_t *content, const struct reins_text *title,
			const struct reins_text *text)
{
	if (content == NULL) {
		return false;
	}
	lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(content, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
			      LV_FLEX_ALIGN_CENTER);

	return add_text(content, title, REINS_LVGL_FONT_LARGE, REINS_LVGL_COLOR_TEXT) &&
	       add_text(content, text, REINS_LVGL_FONT_NORMAL, REINS_LVGL_COLOR_TEXT_MUTED);
}

static int morning_open(struct reins_page_context *ctx)
{
	const struct buckle_button button = {
		.id = "evening",
		.title_id = &gallery_evening,
		.clicked = open_evening,
	};

	reins_lvgl_set_background(ctx, &asset_morning);

	return add_content(reins_layout_content(ctx, &button, 1), &gallery_morning,
			   &gallery_morning_text)
		       ? 0
		       : -ENOMEM;
}

static int evening_open(struct reins_page_context *ctx)
{
	reins_lvgl_set_background(ctx, &asset_evening);

	return add_content(reins_layout_content(ctx, NULL, 0), &gallery_evening,
			   &gallery_evening_text)
		       ? 0
		       : -ENOMEM;
}

REINS_PAGE_DEFINE(gallery, morning, &gallery_morning, struct reins_no_state, .open = morning_open,
		  .assets = REINS_ASSETS(&asset_morning));
REINS_PAGE_DEFINE(gallery, evening, &gallery_evening, struct reins_no_state, .open = evening_open,
		  .assets = REINS_ASSETS(&asset_evening));
