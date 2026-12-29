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

int reins_lvgl_check_contrast(const uint32_t *colors)
{
	int weak = 0;

	ARRAY_FOR_EACH_PTR(pairs, pair) {
		int value = reins_lvgl_contrast(
			lv_color_hex(reins_lvgl_theme_color(colors, pair->front)),
			lv_color_hex(reins_lvgl_theme_color(colors, pair->back)));

		if (value < pair->minimum) {
			LOG_WRN("%s has a contrast of %d.%02d, it needs %d.%02d", pair->name,
				value / 100, value % 100, pair->minimum / 100, pair->minimum % 100);
			weak++;
		}
	}

	return weak;
}

int reins_lvgl_check_dialog_contrast(void)
{
	return -ENOSYS;
}
