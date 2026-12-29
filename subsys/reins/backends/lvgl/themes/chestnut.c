/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Chestnut, a dark theme in the colors of a brown horse. It takes the shapes of
 * the default theme of LVGL and only changes the colors and fonts.
 */

#include <errno.h>
#include <stddef.h>
#include <stdint.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>

#ifdef CONFIG_REINS_LVGL_THEME_CHESTNUT_MONTSERRAT
const lv_font_t *const reins_lvgl_chestnut_fonts[REINS_LVGL_FONT_COUNT] = {
	[REINS_LVGL_FONT_SMALL] = &lv_font_montserrat_14,
	[REINS_LVGL_FONT_NORMAL] = &lv_font_montserrat_18,
	[REINS_LVGL_FONT_LARGE] = &lv_font_montserrat_28,
};
#endif

static struct {
	lv_style_t screen;
	lv_style_t card;
	lv_style_t button;
	lv_style_t focused;
	lv_style_t edited;
} styles;

static void init_styles(void)
{
	lv_style_init(&styles.screen);
	lv_style_set_bg_color(&styles.screen, reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND));
	lv_style_set_text_color(&styles.screen, reins_lvgl_color(REINS_LVGL_COLOR_TEXT));

	lv_style_init(&styles.card);
	lv_style_set_bg_color(&styles.card, reins_lvgl_color(REINS_LVGL_COLOR_SURFACE));
	lv_style_set_border_width(&styles.card, 0);
	lv_style_set_text_color(&styles.card, reins_lvgl_color(REINS_LVGL_COLOR_TEXT));

	lv_style_init(&styles.button);
	lv_style_set_text_color(&styles.button, reins_lvgl_color(REINS_LVGL_COLOR_ON_PRIMARY));

	/*
	 * The active widget has a frame. Widgets are often in the primary color, so
	 * the frame needs another one.
	 */
	lv_style_init(&styles.focused);
	lv_style_set_outline_color(&styles.focused, reins_lvgl_color(REINS_LVGL_COLOR_FOCUS));
	lv_style_set_outline_opa(&styles.focused, LV_OPA_COVER);
	lv_style_set_outline_width(&styles.focused, 3);
	lv_style_set_outline_pad(&styles.focused, 3);

	lv_style_init(&styles.edited);
	lv_style_set_outline_color(&styles.edited, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY));
	lv_style_set_outline_opa(&styles.edited, LV_OPA_COVER);
	lv_style_set_outline_width(&styles.edited, 3);
	lv_style_set_outline_pad(&styles.edited, 3);
}

static int chestnut_init(lv_display_t *display, lv_theme_t *theme)
{
	lv_color_t primary = reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY);
	lv_theme_t *parent = lv_theme_default_init(display, primary, primary, true,
						   reins_lvgl_font(REINS_LVGL_FONT_NORMAL));

	if (parent == NULL) {
		return -ENOMEM;
	}

	init_styles();
	lv_theme_set_parent(theme, parent);

	return 0;
}

static void chestnut_apply(lv_obj_t *obj)
{
	if (lv_obj_get_parent(obj) == NULL) {
		lv_obj_add_style(obj, &styles.screen, LV_PART_MAIN);
	} else if (lv_obj_check_type(obj, &lv_obj_class)) {
		lv_obj_add_style(obj, &styles.card, LV_PART_MAIN);
	} else if (lv_obj_check_type(obj, &lv_button_class)) {
		lv_obj_add_style(obj, &styles.button, LV_PART_MAIN);
	}

	if (lv_obj_is_group_def(obj)) {
		lv_obj_add_style(obj, &styles.focused, LV_STATE_FOCUS_KEY);
	}
	if (lv_obj_is_editable(obj)) {
		lv_obj_add_style(obj, &styles.edited, LV_STATE_EDITED);
	}
}

/* Not a card: no border, no padding, and the background of the screen */
static void chestnut_page(lv_obj_t *container)
{
	lv_obj_remove_style_all(container);
}

/* One role per line */
/* clang-format off */
static const uint32_t colors[REINS_LVGL_COLOR_COUNT] = {
	[REINS_LVGL_COLOR_BACKGROUND] = REINS_LVGL_RGB(0x1c1210),
	[REINS_LVGL_COLOR_SURFACE] = REINS_LVGL_RGB(0x33231e),
	[REINS_LVGL_COLOR_TEXT] = REINS_LVGL_RGB(0xf6ece4),
	[REINS_LVGL_COLOR_TEXT_MUTED] = REINS_LVGL_RGB(0xc0aa9c),
	[REINS_LVGL_COLOR_PRIMARY] = REINS_LVGL_RGB(0xe08b4c),
	[REINS_LVGL_COLOR_ON_PRIMARY] = REINS_LVGL_RGB(0x1c1210),
	[REINS_LVGL_COLOR_ERROR] = REINS_LVGL_RGB(0xff8a7a),
	[REINS_LVGL_COLOR_FOCUS] = REINS_LVGL_RGB(0xf6ece4),
};
/* clang-format on */

static const uint8_t spacing[REINS_LVGL_SPACING_COUNT] = {
	[REINS_LVGL_SPACING_SMALL] = 4,
	[REINS_LVGL_SPACING_NORMAL] = 8,
	[REINS_LVGL_SPACING_LARGE] = 12,
};

const struct reins_lvgl_theme reins_lvgl_theme = {
	.colors = colors,
	.fonts = reins_lvgl_chestnut_fonts,
	.spacing = spacing,
	.init = chestnut_init,
	.apply = chestnut_apply,
	.page = chestnut_page,
};
