/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Connects the theme of the image with LVGL. */

#include <errno.h>
#include <stddef.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/sys/util.h>

#include <lvgl.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_theme.h>

#include "reins_lvgl_internal.h"

LOG_MODULE_DECLARE(reins_lvgl, CONFIG_REINS_BACKEND_LVGL_LOG_LEVEL);

#define ROLE_NAME(role) [role] = #role

/* One role per line */
/* clang-format off */
static const char *const color_names[] = {
	ROLE_NAME(REINS_LVGL_COLOR_BACKGROUND),
	ROLE_NAME(REINS_LVGL_COLOR_SURFACE),
	ROLE_NAME(REINS_LVGL_COLOR_TEXT),
	ROLE_NAME(REINS_LVGL_COLOR_TEXT_MUTED),
	ROLE_NAME(REINS_LVGL_COLOR_PRIMARY),
	ROLE_NAME(REINS_LVGL_COLOR_ON_PRIMARY),
	ROLE_NAME(REINS_LVGL_COLOR_ERROR),
};

static const char *const font_names[] = {
	ROLE_NAME(REINS_LVGL_FONT_SMALL),
	ROLE_NAME(REINS_LVGL_FONT_NORMAL),
	ROLE_NAME(REINS_LVGL_FONT_LARGE),
};
/* clang-format on */

BUILD_ASSERT(ARRAY_SIZE(color_names) == REINS_LVGL_COLOR_COUNT);
BUILD_ASSERT(ARRAY_SIZE(font_names) == REINS_LVGL_FONT_COUNT);

lv_color_t reins_lvgl_color(enum reins_lvgl_color_role role)
{
	__ASSERT_NO_MSG(role < REINS_LVGL_COLOR_COUNT);

	return lv_color_hex(reins_lvgl_theme.colors[role]);
}

const lv_font_t *reins_lvgl_font(enum reins_lvgl_font_role role)
{
	__ASSERT_NO_MSG(role < REINS_LVGL_FONT_COUNT);

	return reins_lvgl_theme.fonts[role];
}

/* Called by LVGL, see lvgl_default_font.h. The first time is before is_complete(). */
const lv_font_t *reins_lvgl_default_font(void)
{
	return reins_lvgl_theme.fonts != NULL ? reins_lvgl_font(REINS_LVGL_FONT_NORMAL) : NULL;
}

/* Without this check, a forgotten color would just be black. */
static bool is_complete(void)
{
	bool complete = true;

	for (size_t i = 0; i < REINS_LVGL_COLOR_COUNT; i++) {
		if (reins_lvgl_theme.colors == NULL ||
		    reins_lvgl_theme.colors[i] < REINS_LVGL_RGB(0)) {
			LOG_ERR("The theme has no %s", color_names[i]);
			complete = false;
		}
	}

	for (size_t i = 0; i < REINS_LVGL_FONT_COUNT; i++) {
		if (reins_lvgl_theme.fonts == NULL || reins_lvgl_theme.fonts[i] == NULL) {
			LOG_ERR("The theme has no %s", font_names[i]);
			complete = false;
		}
	}

	return complete;
}

/* Called for every new widget, after the parent of the theme */
static void apply(lv_theme_t *theme, lv_obj_t *obj)
{
	ARG_UNUSED(theme);

	if (reins_lvgl_theme.apply != NULL) {
		reins_lvgl_theme.apply(obj);
	}
}

int reins_lvgl_theme_init(lv_display_t *display)
{
	lv_theme_t *theme;
	int ret;

	if (!is_complete()) {
		return -EINVAL;
	}

	theme = lv_theme_create();
	if (theme == NULL) {
		return -ENOMEM;
	}

	if (reins_lvgl_theme.init != NULL) {
		ret = reins_lvgl_theme.init(display, theme);
		if (ret != 0) {
			lv_theme_delete(theme);
			return ret;
		}
	}

	lv_theme_set_apply_cb(theme, apply);
	lv_display_set_theme(display, theme);

	/* The screen is older than the theme. */
	lv_theme_apply(lv_display_get_screen_active(display));

	return 0;
}
