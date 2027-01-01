/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* A theme that Reins does not accept, because roles are missing. */

#include <stdint.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl_theme.h>

#ifndef CONFIG_TEST_THEME_NO_FONTS
/* Without REINS_LVGL_FONT_LARGE. The other fonts do not matter, nothing is drawn. */
static const lv_font_t font;
static const lv_font_t *const fonts[REINS_LVGL_FONT_COUNT] = {
	[REINS_LVGL_FONT_SMALL] = &font,
	[REINS_LVGL_FONT_NORMAL] = &font,
};
#endif

/* Without REINS_LVGL_COLOR_ERROR */
static const uint32_t colors[REINS_LVGL_COLOR_COUNT] = {
	/* Black, but not forgotten */
	[REINS_LVGL_COLOR_BACKGROUND] = REINS_LVGL_RGB(0x000000),
	[REINS_LVGL_COLOR_SURFACE] = REINS_LVGL_RGB(0x202020),
	[REINS_LVGL_COLOR_TEXT] = REINS_LVGL_RGB(0xffffff),
	[REINS_LVGL_COLOR_TEXT_MUTED] = REINS_LVGL_RGB(0x808080),
	[REINS_LVGL_COLOR_PRIMARY] = REINS_LVGL_RGB(0x00ff00),
	[REINS_LVGL_COLOR_ON_PRIMARY] = REINS_LVGL_RGB(0x000000),
};

const struct reins_lvgl_theme reins_lvgl_theme = {
	.colors = colors,
#ifndef CONFIG_TEST_THEME_NO_FONTS
	.fonts = fonts,
#endif
};
