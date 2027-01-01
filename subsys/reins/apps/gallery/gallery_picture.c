/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * A page with a picture behind its content. The page only names the picture and says that it is the
 * background. Reins does the rest.
 */

#include <errno.h>
#include <stdbool.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>
#include <reins_assets.h>

#include "gallery.h"

REINS_TEXT_DEFINE(gallery_morning, "Morning");
REINS_TEXT_DEFINE(gallery_morning_text, "Every text is easy to read, whatever the picture shows.");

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

static int morning_open(struct reins_page_context *ctx)
{
	lv_obj_t *content = reins_layout_content(ctx, NULL, 0);

	if (content == NULL) {
		return -ENOMEM;
	}
	reins_lvgl_set_background(ctx, &asset_morning);

	lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(content, LV_FLEX_ALIGN_SPACE_EVENLY, LV_FLEX_ALIGN_CENTER,
			      LV_FLEX_ALIGN_CENTER);
	if (!add_text(content, &gallery_morning, REINS_LVGL_FONT_LARGE, REINS_LVGL_COLOR_TEXT) ||
	    !add_text(content, &gallery_morning_text, REINS_LVGL_FONT_NORMAL,
		      REINS_LVGL_COLOR_TEXT_MUTED)) {
		return -ENOMEM;
	}

	return 0;
}

REINS_PAGE_DEFINE(gallery, morning, &gallery_morning, struct reins_no_state, .open = morning_open,
		  .assets = REINS_ASSETS(&asset_morning));
