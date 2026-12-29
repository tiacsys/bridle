/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The smallest useful theme: it does not build on a theme of LVGL, and its fonts are
 * not Montserrat.
 */

#include <stdint.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl_theme.h>

static lv_style_t screen_style;
static lv_style_t button_style;

static int test_init(lv_display_t *display, lv_theme_t *theme)
{
	LV_UNUSED(display);
	LV_UNUSED(theme);

	lv_style_init(&screen_style);
	lv_style_set_bg_opa(&screen_style, LV_OPA_COVER);
	lv_style_set_bg_color(&screen_style, reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND));

	lv_style_init(&button_style);
	lv_style_set_bg_opa(&button_style, LV_OPA_COVER);
	lv_style_set_bg_color(&button_style, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY));

	return 0;
}

static void test_apply(lv_obj_t *obj)
{
	if (lv_obj_get_parent(obj) == NULL) {
		lv_obj_add_style(obj, &screen_style, LV_PART_MAIN);
	} else if (lv_obj_check_type(obj, &lv_button_class)) {
		lv_obj_add_style(obj, &button_style, LV_PART_MAIN);
	}
}

static void test_page(lv_obj_t *container)
{
	lv_obj_set_style_pad_left(container, 7, LV_PART_MAIN);
}

#ifndef CONFIG_TEST_THEME_NO_FONTS
static const lv_font_t *const fonts[REINS_LVGL_FONT_COUNT] = {
	[REINS_LVGL_FONT_SMALL] = &lv_font_unscii_8,
	[REINS_LVGL_FONT_NORMAL] = &lv_font_unscii_16,
#ifndef CONFIG_TEST_THEME_INCOMPLETE
	[REINS_LVGL_FONT_LARGE] = &lv_font_unscii_16,
#endif
};
#endif

/* One role per line */
/* clang-format off */
static const uint32_t colors[REINS_LVGL_COLOR_COUNT] = {
	/* Black, but not forgotten */
	[REINS_LVGL_COLOR_BACKGROUND] = REINS_LVGL_RGB(0x000000),
	[REINS_LVGL_COLOR_SURFACE] = REINS_LVGL_RGB(0x202020),
	[REINS_LVGL_COLOR_TEXT] = REINS_LVGL_RGB(0xffffff),
	[REINS_LVGL_COLOR_TEXT_MUTED] = REINS_LVGL_RGB(0x808080),
	[REINS_LVGL_COLOR_PRIMARY] = REINS_LVGL_RGB(0x00ff00),
	[REINS_LVGL_COLOR_ON_PRIMARY] = REINS_LVGL_RGB(0x000000),
#ifndef CONFIG_TEST_THEME_INCOMPLETE
	[REINS_LVGL_COLOR_ERROR] = REINS_LVGL_RGB(0xff0000),
#endif
};
/* clang-format on */

const struct reins_lvgl_theme reins_lvgl_theme = {
	.colors = colors,
#ifndef CONFIG_TEST_THEME_NO_FONTS
	.fonts = fonts,
#endif
	.init = test_init,
	.apply = test_apply,
	.page = test_page,
};
