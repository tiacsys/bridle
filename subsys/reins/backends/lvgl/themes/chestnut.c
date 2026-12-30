/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Chestnut, a dark theme in the colors of a brown horse. It takes the shapes of
 * the default theme of LVGL and only changes the colors, the fonts and the states.
 */

#include <errno.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>

#ifdef CONFIG_REINS_LVGL_THEME_CHESTNUT_MONTSERRAT
const lv_font_t *const reins_lvgl_chestnut_fonts[REINS_LVGL_FONT_COUNT] = {
#ifdef CONFIG_REINS_LVGL_FONT_MONTSERRAT_DE
	[REINS_LVGL_FONT_SMALL] = &reins_lvgl_montserrat_14,
	[REINS_LVGL_FONT_NORMAL] = &reins_lvgl_montserrat_18,
	[REINS_LVGL_FONT_LARGE] = &reins_lvgl_montserrat_28,
#else
	[REINS_LVGL_FONT_SMALL] = &lv_font_montserrat_14,
	[REINS_LVGL_FONT_NORMAL] = &lv_font_montserrat_18,
	[REINS_LVGL_FONT_LARGE] = &lv_font_montserrat_28,
#endif
};
#endif

static struct {
	lv_style_t screen;
	lv_style_t card;
	lv_style_t button;
	lv_style_t focused;
	lv_style_t edited;
	lv_style_t edited_knob;
	lv_style_t pressed;
	lv_style_t disabled;
	lv_style_t disabled_indicator;
	lv_style_t disabled_knob;
} styles;

/* How much a pressed widget becomes lighter, about 15 % */
#define LIGHTER 38

static void init_frame(lv_style_t *style, lv_color_t color, int32_t width, int32_t pad)
{
	lv_style_init(style);
	lv_style_set_outline_color(style, color);
	lv_style_set_outline_opa(style, LV_OPA_COVER);
	lv_style_set_outline_width(style, width);
	lv_style_set_outline_pad(style, pad);
}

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
	 * The active widget has a frame. Widgets are often in the primary color, so the
	 * frame needs another one. While the user changes a value, the knob is a ring, so
	 * that the difference is not only the color of the frame.
	 */
	init_frame(&styles.focused, reins_lvgl_color(REINS_LVGL_COLOR_FOCUS), 3, 3);
	init_frame(&styles.edited, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY), 3, 3);

	lv_style_init(&styles.edited_knob);
	lv_style_set_bg_color(&styles.edited_knob, reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND));
	lv_style_set_border_width(&styles.edited_knob, 4);
	lv_style_set_border_color(&styles.edited_knob, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY));

	/* The theme of LVGL makes it darker, which nobody sees on a surface. */
	lv_style_init(&styles.pressed);
	lv_style_set_recolor(&styles.pressed, reins_lvgl_color(REINS_LVGL_COLOR_TEXT));
	lv_style_set_recolor_opa(&styles.pressed, LIGHTER);

	/*
	 * A widget that is disabled is empty, with a thin line at its edge. The theme of LVGL
	 * turns everything gray instead, and then the text is hard to read. The line is an
	 * outline, because a border would move the text.
	 */
	init_frame(&styles.disabled, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED), 1, -1);
	lv_style_set_recolor_opa(&styles.disabled, LV_OPA_TRANSP);
	lv_style_set_bg_opa(&styles.disabled, LV_OPA_TRANSP);
	lv_style_set_shadow_width(&styles.disabled, 0);
	lv_style_set_text_color(&styles.disabled, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED));

	/* The knob covers the bar below it. */
	lv_style_init(&styles.disabled_knob);
	lv_style_set_bg_color(&styles.disabled_knob, reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND));
	lv_style_set_border_width(&styles.disabled_knob, 1);
	lv_style_set_border_color(&styles.disabled_knob,
				  reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED));

	lv_style_init(&styles.disabled_indicator);
	lv_style_set_recolor_opa(&styles.disabled_indicator, LV_OPA_TRANSP);
	lv_style_set_bg_color(&styles.disabled_indicator,
			      reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED));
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
		lv_obj_add_style(obj, &styles.pressed, LV_STATE_PRESSED);
		lv_obj_add_style(obj, &styles.disabled, LV_STATE_DISABLED);
#ifdef CONFIG_LV_USE_SLIDER
	} else if (lv_obj_check_type(obj, &lv_slider_class)) {
		lv_obj_add_style(obj, &styles.edited_knob, LV_PART_KNOB | LV_STATE_EDITED);
		lv_obj_add_style(obj, &styles.pressed, LV_PART_KNOB | LV_STATE_PRESSED);
		lv_obj_add_style(obj, &styles.disabled, LV_STATE_DISABLED);
		lv_obj_add_style(obj, &styles.disabled_indicator,
				 LV_PART_INDICATOR | LV_STATE_DISABLED);
		lv_obj_add_style(obj, &styles.disabled_knob, LV_PART_KNOB | LV_STATE_DISABLED);
#endif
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

#ifdef CONFIG_REINS_LVGL_DIALOG_EFFECTS

/* The user recognizes the page, but does not try to read it. */
#define BLUR_RADIUS 12

/* A wide shadow needs a lot of memory, see the option. Half of the width is outside of the box. */
#define SHADOW_WIDTH 20

static void chestnut_dialog(lv_obj_t *cover, lv_obj_t *box)
{
	if (IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_SHADOW)) {
		lv_obj_set_style_shadow_color(box, lv_color_black(), 0);
		lv_obj_set_style_shadow_width(box, SHADOW_WIDTH, 0);
		lv_obj_set_style_shadow_offset_y(box, 4, 0);
	}
	if (IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_TRANSLUCENT)) {
		/* All texts stay easy to read, also over a white page. */
		lv_obj_set_style_bg_opa(
			box, IS_ENABLED(CONFIG_REINS_DIALOG_DIM) ? LV_OPA_80 : LV_OPA_90, 0);
	}
	if (IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_BLUR)) {
		/*
		 * The whole page, not only the part behind the box: LVGL draws exactly the area
		 * of the widget again, so each time the result is the same.
		 */
		lv_obj_set_style_blur_backdrop(cover, true, 0);
		lv_obj_set_style_blur_radius(cover, BLUR_RADIUS, 0);
	}
}

#endif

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
#ifdef CONFIG_REINS_ASSETS
	.picture_opa = LV_OPA_COVER * CONFIG_REINS_LVGL_THEME_CHESTNUT_PICTURE / 100,
#endif
	.init = chestnut_init,
	.apply = chestnut_apply,
	.page = chestnut_page,
#ifdef CONFIG_REINS_LVGL_DIALOG_EFFECTS
	.dialog = chestnut_dialog,
#endif
};
