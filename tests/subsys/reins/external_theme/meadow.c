/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * A small but complete theme in a module of its own. It does not build on a theme of LVGL,
 * and its fonts are not Montserrat.
 */

#include <stdint.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl_theme.h>

/* One role per line */
/* clang-format off */
static const uint32_t colors[REINS_LVGL_COLOR_COUNT] = {
	[REINS_LVGL_COLOR_BACKGROUND] = REINS_LVGL_RGB(0x000000),
	[REINS_LVGL_COLOR_SURFACE] = REINS_LVGL_RGB(0x202020),
	[REINS_LVGL_COLOR_TEXT] = REINS_LVGL_RGB(0xffffff),
	[REINS_LVGL_COLOR_TEXT_MUTED] = REINS_LVGL_RGB(0xa0a0a0),
	[REINS_LVGL_COLOR_PRIMARY] = REINS_LVGL_RGB(0x00ff00),
	[REINS_LVGL_COLOR_ON_PRIMARY] = REINS_LVGL_RGB(0x000000),
	[REINS_LVGL_COLOR_ERROR] = REINS_LVGL_RGB(0xff8080),
};
/* clang-format on */

static const lv_font_t *const fonts[REINS_LVGL_FONT_COUNT] = {
	[REINS_LVGL_FONT_SMALL] = &lv_font_unscii_8,
	[REINS_LVGL_FONT_NORMAL] = &lv_font_unscii_16,
	[REINS_LVGL_FONT_LARGE] = &lv_font_unscii_16,
};

/* The other spaces follow from this one. */
static const uint8_t spacing[REINS_LVGL_SPACING_COUNT] = {
	[REINS_LVGL_SPACING_NORMAL] = 10,
};

static lv_style_t screen;
static lv_style_t button;
static lv_style_t focused;
static lv_style_t edited;
static lv_style_t pressed;
static lv_style_t disabled;

static int meadow_init(lv_display_t *display, lv_theme_t *theme)
{
	LV_UNUSED(display);
	LV_UNUSED(theme);

	lv_style_init(&screen);
	lv_style_set_bg_opa(&screen, LV_OPA_COVER);
	lv_style_set_bg_color(&screen, reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND));
	lv_style_set_text_color(&screen, reins_lvgl_color(REINS_LVGL_COLOR_TEXT));

	lv_style_init(&button);
	lv_style_set_bg_opa(&button, LV_OPA_COVER);
	lv_style_set_bg_color(&button, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY));
	lv_style_set_text_color(&button, reins_lvgl_color(REINS_LVGL_COLOR_ON_PRIMARY));

	lv_style_init(&focused);
	lv_style_set_outline_width(&focused, 2);
	lv_style_set_outline_pad(&focused, 2);
	lv_style_set_outline_color(&focused, reins_lvgl_color(REINS_LVGL_COLOR_FOCUS));

	lv_style_init(&edited);
	lv_style_set_outline_width(&edited, 4);

	lv_style_init(&pressed);
	lv_style_set_translate_y(&pressed, 2);

	lv_style_init(&disabled);
	lv_style_set_bg_opa(&disabled, LV_OPA_TRANSP);
	lv_style_set_text_color(&disabled, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED));

	return 0;
}

static void meadow_apply(lv_obj_t *obj)
{
	if (lv_obj_get_parent(obj) == NULL) {
		lv_obj_add_style(obj, &screen, LV_PART_MAIN);
	} else if (lv_obj_check_type(obj, &lv_button_class)) {
		lv_obj_add_style(obj, &button, LV_PART_MAIN);
		lv_obj_add_style(obj, &pressed, LV_STATE_PRESSED);
		lv_obj_add_style(obj, &disabled, LV_STATE_DISABLED);
	}

	/* Every widget that the user can reach with keys, as in the theme of LVGL */
	if (lv_obj_is_group_def(obj)) {
		lv_obj_add_style(obj, &focused, LV_STATE_FOCUS_KEY);
		lv_obj_add_style(obj, &edited, LV_STATE_EDITED);
	}
}

static void meadow_page(lv_obj_t *container)
{
	lv_obj_set_style_pad_left(container, 7, LV_PART_MAIN);
}

#ifdef CONFIG_MEADOW_DIALOG_FRAME
static void meadow_dialog(lv_obj_t *cover, lv_obj_t *box)
{
	LV_UNUSED(cover);

	lv_obj_set_style_border_color(box, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY), 0);
}
#endif

const struct reins_lvgl_theme reins_lvgl_theme = {
	.colors = colors,
	.fonts = fonts,
	.spacing = spacing,
	.init = meadow_init,
	.apply = meadow_apply,
	.page = meadow_page,
#ifdef CONFIG_MEADOW_DIALOG_FRAME
	.dialog = meadow_dialog,
#endif
};
