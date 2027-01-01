/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The page as a grid: one tile for each app, with a large icon and the title below it */

#include <errno.h>
#include <stddef.h>

#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>
#include <reins_icons.h>

#include "launcher.h"

/* As many tiles as possible are next to each other, but none is narrower. In pixels. */
#define TILE_MIN_WIDTH (CONFIG_REINS_ICON_LARGE + 40)

/* More widget memory than one tile needs, not counting its title */
#define TILE_SIZE (sizeof(void *) > 4 ? 2048 : 1280)

static void open_app(lv_event_t *event)
{
	const struct reins_app *app = lv_event_get_user_data(event);

	/* The name of an app alone means its default page. */
	reins_open(app->name, NULL, 0);
}

static int32_t tile_width(lv_obj_t *grid)
{
	int32_t gap = lv_obj_get_style_pad_column(grid, LV_PART_MAIN);
	int32_t width;
	int32_t columns;

	/* The width of the page is only known after that. */
	lv_obj_update_layout(grid);
	width = lv_obj_get_content_width(grid);
	columns = MAX((width + gap) / (TILE_MIN_WIDTH + gap), 1);

	return (width - (columns - 1) * gap) / columns;
}

static bool add_tile(lv_obj_t *grid, const struct reins_app *app, int32_t width)
{
	const lv_font_t *font = reins_lvgl_font(REINS_LVGL_FONT_NORMAL);
	int32_t space = reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL);
	lv_obj_t *tile;
	lv_obj_t *image;
	lv_obj_t *title;

	if (!reins_lvgl_has_memory(TILE_SIZE)) {
		return false;
	}

	tile = lv_button_create(grid);
	if (tile == NULL) {
		return false;
	}
	lv_obj_set_size(tile, width, LV_SIZE_CONTENT);
	lv_obj_set_flex_flow(tile, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_flex_align(tile, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER,
			      LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_pad_all(tile, space, 0);
	lv_obj_set_style_pad_row(tile, reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL), 0);
	/* A tile is a button, but it should not stand out like one. */
	lv_obj_set_style_bg_color(tile, reins_lvgl_color(REINS_LVGL_COLOR_SURFACE), 0);
	lv_obj_set_style_text_color(tile, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), 0);
	lv_obj_set_style_shadow_width(tile, 0, 0);
	reins_lvgl_set_id(tile, app->name);

	image = lv_image_create(tile);
	title = lv_label_create(tile);
	if (image == NULL || title == NULL) {
		return false;
	}
	reins_lvgl_set_icon(image, app->icon != NULL ? app->icon : &icon_apps, REINS_ICON_LARGE);

	/* A longer title ends with dots. With a variable height, it would get a second line. */
	lv_label_set_long_mode(title, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_size(title, LV_PCT(100), lv_font_get_line_height(font));
	lv_obj_set_style_text_align(title, LV_TEXT_ALIGN_CENTER, 0);
	reins_lvgl_set_text(title, app->title);

	return lv_obj_add_event_cb(tile, open_app, LV_EVENT_CLICKED, (void *)app) != NULL;
}

static int launcher_open(struct reins_page_context *ctx)
{
	/* The same part of the page as for a list, only the rows have several tiles. */
	lv_obj_t *grid = reins_layout_list(ctx);
	int32_t width;

	if (grid == NULL) {
		return -ENOMEM;
	}
	lv_obj_set_flex_flow(grid, LV_FLEX_FLOW_ROW_WRAP);
	lv_obj_set_style_pad_column(grid, reins_lvgl_spacing(REINS_LVGL_SPACING_NORMAL), 0);
	width = tile_width(grid);

	for (const struct reins_app *app = launcher_next(NULL); app != NULL;
	     app = launcher_next(app)) {
		if (!add_tile(grid, app, width)) {
			return -ENOMEM;
		}
	}

	return 0;
}

REINS_PAGE_DEFINE(launcher, main, &launcher_title, struct reins_no_state, .open = launcher_open);
