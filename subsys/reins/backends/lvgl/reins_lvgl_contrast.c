/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The contrast of colors as WCAG 2 defines it,
 * see https://www.w3.org/TR/WCAG22/#dfn-contrast-ratio
 */

#include <errno.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>

#include "reins_lvgl_internal.h"

LOG_MODULE_DECLARE(reins_lvgl, CONFIG_REINS_BACKEND_LVGL_LOG_LEVEL);

/* The smallest contrast in hundredths, WCAG level AA. A frame has the same as large text. */
#define MIN_TEXT  450
#define MIN_FRAME 300

struct pair {
	const char *name;
	uint8_t front;
	uint8_t back;
	uint16_t minimum;
};

#define PAIR(_front, _back, _minimum)                                                              \
	{                                                                                          \
		.name = #_front " on " #_back,                                                     \
		.front = REINS_LVGL_COLOR_##_front,                                                \
		.back = REINS_LVGL_COLOR_##_back,                                                  \
		.minimum = _minimum,                                                               \
	}

/*
 * All colors that Reins, Buckles and the samples draw on each other. The roles in lvgl.h say
 * the same in words. A new role needs a line here for each of its backgrounds.
 */
static const struct pair pairs[] = {
	PAIR(TEXT, BACKGROUND, MIN_TEXT),
	PAIR(TEXT, SURFACE, MIN_TEXT),
	PAIR(TEXT_MUTED, BACKGROUND, MIN_TEXT),
	PAIR(TEXT_MUTED, SURFACE, MIN_TEXT),
	PAIR(ERROR, BACKGROUND, MIN_TEXT),
	PAIR(ERROR, SURFACE, MIN_TEXT),
	PAIR(ON_PRIMARY, PRIMARY, MIN_TEXT),
	/* Buttons, curves, the frame while the user changes a value, and large text */
	PAIR(PRIMARY, BACKGROUND, MIN_FRAME),
	PAIR(PRIMARY, SURFACE, MIN_FRAME),
	PAIR(FOCUS, BACKGROUND, MIN_FRAME),
	PAIR(FOCUS, SURFACE, MIN_FRAME),
};

static double linear(uint8_t channel)
{
	double value = channel / 255.0;

	return value <= 0.04045 ? value / 12.92 : pow((value + 0.055) / 1.055, 2.4);
}

static double luminance(lv_color_t color)
{
	return 0.2126 * linear(color.red) + 0.7152 * linear(color.green) +
	       0.0722 * linear(color.blue);
}

static int contrast(lv_color_t a, lv_color_t b)
{
	double light = luminance(a);
	double dark = luminance(b);

	/* Rounded down, so that a color which is only almost good enough fails. */
	return (int)(100 * (MAX(light, dark) + 0.05) / (MIN(light, dark) + 0.05));
}

/* The color that a display with RGB565 shows */
static lv_color_t rounded(lv_color_t color)
{
	return lv_color_make((color.red & 0xf8) | (color.red >> 5),
			     (color.green & 0xfc) | (color.green >> 6),
			     (color.blue & 0xf8) | (color.blue >> 5));
}

int reins_lvgl_contrast(lv_color_t a, lv_color_t b)
{
	return MIN(contrast(a, b), contrast(rounded(a), rounded(b)));
}

/* The log names the pair if it has too little contrast. */
static bool is_weak(const struct pair *pair, lv_color_t front, lv_color_t back, const char *where)
{
	int value = reins_lvgl_contrast(front, back);

	if (value >= pair->minimum) {
		return false;
	}
	LOG_WRN("%s%s has a contrast of %d.%02d, it needs %d.%02d", pair->name, where, value / 100,
		value % 100, pair->minimum / 100, pair->minimum % 100);

	return true;
}

int reins_lvgl_check_contrast(const uint32_t *colors)
{
	int weak = 0;

	ARRAY_FOR_EACH_PTR(pairs, pair) {
		weak += is_weak(pair, lv_color_hex(reins_lvgl_theme_color(colors, pair->front)),
				lv_color_hex(reins_lvgl_theme_color(colors, pair->back)), "");
	}

	return weak;
}

/* The color of the widget over this one */
static lv_color_t over(const lv_obj_t *obj, lv_color_t behind)
{
	return lv_color_mix(lv_obj_get_style_bg_color(obj, LV_PART_MAIN), behind,
			    lv_obj_get_style_bg_opa(obj, LV_PART_MAIN));
}

int reins_lvgl_check_dialog_contrast(void)
{
	/* A blur never makes a page brighter or darker than its brightest and darkest color. */
	lv_color_t on_white = lv_color_white();
	lv_color_t on_black = lv_color_black();
	lv_obj_t *box;
	int weak = 0;

	lvgl_lock();
	box = reins_lvgl_dialog_obj();
	if (box != NULL) {
		const lv_obj_t *cover = lv_obj_get_parent(box);

		on_white = over(box, over(cover, on_white));
		on_black = over(box, over(cover, on_black));
	}
	lvgl_unlock();
	if (box == NULL) {
		return -ENOENT;
	}

	ARRAY_FOR_EACH_PTR(pairs, pair) {
		lv_color_t front = reins_lvgl_color(pair->front);

		if (pair->back == REINS_LVGL_COLOR_SURFACE) {
			weak += is_weak(pair, front, on_white, " in a dialog over a white page");
			weak += is_weak(pair, front, on_black, " in a dialog over a black page");
		}
	}

	return weak;
}

int reins_lvgl_check_picture_contrast(const uint32_t *colors, lv_opa_t opa)
{
	lv_color_t plain =
		lv_color_hex(reins_lvgl_theme_color(colors, REINS_LVGL_COLOR_BACKGROUND));
	lv_color_t on_white = lv_color_mix(lv_color_white(), plain, opa);
	lv_color_t on_black = lv_color_mix(lv_color_black(), plain, opa);
	int weak = 0;

	ARRAY_FOR_EACH_PTR(pairs, pair) {
		lv_color_t front = lv_color_hex(reins_lvgl_theme_color(colors, pair->front));

		if (pair->back == REINS_LVGL_COLOR_BACKGROUND) {
			weak += is_weak(pair, front, on_white, " over a white picture");
			weak += is_weak(pair, front, on_black, " over a black picture");
		}
	}

	return weak;
}
