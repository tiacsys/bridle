/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The roles of the theme: colors, fonts and spaces. Each role has a row. The rows can have
 * the focus, so that a device with keys can scroll to all of them.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "gallery.h"

/* In pixels. They fit in a row of a list. */
#define SWATCH_SIZE 24
#define BLOCK_WIDTH 16

REINS_TEXT_DEFINE(gallery_colors, "Colors");
REINS_TEXT_DEFINE(gallery_fonts, "Text sizes");
REINS_TEXT_DEFINE(gallery_spaces, "Spaces");
REINS_TEXT_DEFINE(gallery_color_sample, "Aa", "very short, shows a color of text");
REINS_TEXT_DEFINE(gallery_font_sample, "Aa 123", "short, shows a text size");

/*
 * What the gallery knows about a color. A role that is missing here still has a row, with its
 * number instead of its name.
 */
struct color {
	/* As in the code, so not translated */
	const char *name;
	/* The colors on which there is text in this color, one bit for each role */
	uint32_t backgrounds;
};

#define ON_PAGE (BIT(REINS_LVGL_COLOR_BACKGROUND) | BIT(REINS_LVGL_COLOR_SURFACE))

/* One role per line */
/* clang-format off */
static const struct color colors[REINS_LVGL_COLOR_COUNT] = {
	[REINS_LVGL_COLOR_BACKGROUND] = {"BACKGROUND"},
	[REINS_LVGL_COLOR_SURFACE] = {"SURFACE"},
	[REINS_LVGL_COLOR_TEXT] = {"TEXT", ON_PAGE},
	[REINS_LVGL_COLOR_TEXT_MUTED] = {"TEXT_MUTED", ON_PAGE},
	[REINS_LVGL_COLOR_PRIMARY] = {"PRIMARY", ON_PAGE},
	[REINS_LVGL_COLOR_ON_PRIMARY] = {"ON_PRIMARY", BIT(REINS_LVGL_COLOR_PRIMARY)},
	[REINS_LVGL_COLOR_ERROR] = {"ERROR", ON_PAGE},
	[REINS_LVGL_COLOR_FOCUS] = {"FOCUS"},
};

static const char *const font_names[REINS_LVGL_FONT_COUNT] = {
	[REINS_LVGL_FONT_SMALL] = "SMALL",
	[REINS_LVGL_FONT_NORMAL] = "NORMAL",
	[REINS_LVGL_FONT_LARGE] = "LARGE",
};

static const char *const spacing_names[REINS_LVGL_SPACING_COUNT] = {
	[REINS_LVGL_SPACING_SMALL] = "SMALL",
	[REINS_LVGL_SPACING_NORMAL] = "NORMAL",
	[REINS_LVGL_SPACING_LARGE] = "LARGE",
};
/* clang-format on */

/* The name is also the id. Without a name, the row has a number. */
static lv_obj_t *add_role(lv_obj_t *list, const char *name, int role, const char *value)
{
	char number[12];
	const struct buckle_row row = {
		.id = name,
		.title = name != NULL ? name : number,
		.value = value,
	};

	snprintk(number, sizeof(number), "%d", role);

	return buckle_list_add(list, &row);
}

/* A rectangle without a style of the theme. The row below it gets the touches. */
static lv_obj_t *add_box(lv_obj_t *row, int32_t width, int32_t height)
{
	lv_obj_t *box = lv_obj_create(row);

	if (box != NULL) {
		lv_obj_remove_style_all(box);
		lv_obj_set_size(box, width, height);
		lv_obj_set_clickable(box, false);
	}

	return box;
}

/*
 * Colors
 */

static bool add_text(lv_obj_t *row, lv_color_t text, lv_color_t background)
{
	lv_obj_t *label = lv_label_create(row);

	if (label == NULL) {
		return false;
	}
	lv_label_set_text(label, reins_text(&gallery_color_sample));
	lv_obj_set_style_text_font(label, reins_lvgl_font(REINS_LVGL_FONT_NORMAL), 0);
	lv_obj_set_style_text_color(label, text, 0);
	lv_obj_set_style_bg_color(label, background, 0);
	lv_obj_set_style_bg_opa(label, LV_OPA_COVER, 0);
	lv_obj_set_style_pad_all(label, reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL), 0);

	return true;
}

static bool add_color(lv_obj_t *list, enum reins_lvgl_color_role role)
{
	const lv_font_t *font = reins_lvgl_font(REINS_LVGL_FONT_SMALL);
	lv_obj_t *row = add_role(list, colors[role].name, role, NULL);
	lv_obj_t *swatch;

	if (row == NULL || !reins_lvgl_has_memory(GALLERY_PART_SIZE)) {
		return false;
	}

	/* The longest name has to fit next to the samples. */
	lv_obj_set_style_text_font(row, font, 0);
	lv_obj_set_height(lv_obj_get_child(row, 0), lv_font_get_line_height(font));
	lv_obj_set_style_pad_column(row, reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL), 0);

	swatch = add_box(row, SWATCH_SIZE, SWATCH_SIZE);
	if (swatch == NULL) {
		return false;
	}
	lv_obj_move_to_index(swatch, 0);
	lv_obj_set_style_margin_right(swatch, reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL), 0);
	lv_obj_set_style_bg_color(swatch, reins_lvgl_color(role), 0);
	lv_obj_set_style_bg_opa(swatch, LV_OPA_COVER, 0);
	/* Without an edge, the color of the surface would be invisible on the row. */
	lv_obj_set_style_border_color(swatch, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED), 0);
	lv_obj_set_style_border_width(swatch, 1, 0);

	for (int i = 0; i < REINS_LVGL_COLOR_COUNT; i++) {
		if ((colors[role].backgrounds & BIT(i)) != 0 &&
		    !add_text(row, reins_lvgl_color(role), reins_lvgl_color(i))) {
			return false;
		}
	}

	return true;
}

static int colors_open(struct reins_page_context *ctx)
{
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}

	for (int i = 0; i < REINS_LVGL_COLOR_COUNT; i++) {
		if (!add_color(list, i)) {
			return -ENOMEM;
		}
	}

	return 0;
}

/*
 * Text sizes
 */

static int fonts_open(struct reins_page_context *ctx)
{
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}

	for (int i = 0; i < REINS_LVGL_FONT_COUNT; i++) {
		lv_obj_t *row = add_role(list, font_names[i], i, NULL);
		lv_obj_t *label;

		if (row == NULL || !reins_lvgl_has_memory(GALLERY_PART_SIZE)) {
			return -ENOMEM;
		}
		label = lv_label_create(row);
		if (label == NULL) {
			return -ENOMEM;
		}
		lv_label_set_text(label, reins_text(&gallery_font_sample));
		lv_obj_set_style_text_font(label, reins_lvgl_font(i), 0);
	}

	return 0;
}

/*
 * Spaces
 */

static int spaces_open(struct reins_page_context *ctx)
{
	lv_obj_t *list = reins_layout_list(ctx);

	if (list == NULL) {
		return -ENOMEM;
	}

	for (int i = 0; i < REINS_LVGL_SPACING_COUNT; i++) {
		int32_t space = reins_lvgl_spacing(i);
		char value[12];
		lv_obj_t *row;
		lv_obj_t *blocks;

		snprintk(value, sizeof(value), "%d px", (int)space);
		row = add_role(list, spacing_names[i], i, value);
		if (row == NULL || !reins_lvgl_has_memory(GALLERY_PART_SIZE)) {
			return -ENOMEM;
		}

		/* The space is between two blocks, which are the borders of one widget. */
		blocks = add_box(row, 2 * BLOCK_WIDTH + space, SWATCH_SIZE);
		if (blocks == NULL) {
			return -ENOMEM;
		}
		lv_obj_move_to_index(blocks, 1);
		lv_obj_set_style_border_color(blocks, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY),
					      0);
		lv_obj_set_style_border_width(blocks, BLOCK_WIDTH, 0);
		lv_obj_set_style_border_side(blocks, LV_BORDER_SIDE_LEFT | LV_BORDER_SIDE_RIGHT, 0);
	}

	return 0;
}

REINS_PAGE_DEFINE(gallery, colors, &gallery_colors, struct reins_no_state, .open = colors_open);
REINS_PAGE_DEFINE(gallery, fonts, &gallery_fonts, struct reins_no_state, .open = fonts_open);
REINS_PAGE_DEFINE(gallery, spaces, &gallery_spaces, struct reins_no_state, .open = spaces_open);
