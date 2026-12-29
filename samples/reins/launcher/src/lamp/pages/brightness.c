/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The brightness page shows a number, and two buttons change it. */

#include <errno.h>

#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "lamp/lamp_app.h"

LOG_MODULE_DECLARE(lamp, CONFIG_LAMP_LOG_LEVEL);

/* In percent */
#define STEP 10

REINS_TEXT_DEFINE(lamp_lighter, "Lighter");
REINS_TEXT_DEFINE(lamp_darker, "Darker");

struct brightness_page {
	struct lamp *lamp;
	lv_obj_t *number;
};

static void show_brightness(struct brightness_page *page)
{
	lv_label_set_text_fmt(page->number, "%d %%", page->lamp->brightness);
}

static void change_brightness(struct brightness_page *page, int step)
{
	lamp_change_brightness(page->lamp, step);
	show_brightness(page);
}

static void darker(lv_event_t *event)
{
	change_brightness(lv_event_get_user_data(event), -STEP);
}

static void lighter(lv_event_t *event)
{
	change_brightness(lv_event_get_user_data(event), STEP);
}

static int brightness_open(struct reins_page_context *ctx)
{
	struct brightness_page *page = ctx->state;
	const struct buckle_button buttons[] = {
		{
			.id = "darker",
			.title = reins_text(&lamp_darker),
			.clicked = darker,
			.user_data = page,
		},
		{
			.id = "lighter",
			.title = reins_text(&lamp_lighter),
			.clicked = lighter,
			.user_data = page,
		},
	};
	lv_obj_t *content = reins_layout_content(ctx, buttons, ARRAY_SIZE(buttons));

	if (content == NULL) {
		return -ENOMEM;
	}

	page->lamp = REINS_APP_STATE(lamp, ctx);
	page->number = lv_label_create(content);
	if (page->number == NULL) {
		return -ENOMEM;
	}
	reins_lvgl_set_id(page->number, "brightness");
	lv_obj_set_style_text_font(page->number, reins_lvgl_font(REINS_LVGL_FONT_LARGE), 0);
	lv_obj_center(page->number);
	show_brightness(page);

	return 0;
}

static void brightness_close(struct reins_page_context *ctx)
{
	const struct brightness_page *page = ctx->state;

	LOG_INF("Brightness %d %%", page->lamp->brightness);
}

REINS_PAGE_DEFINE(lamp, brightness, &lamp_brightness, struct brightness_page,
		  .open = brightness_open, .close = brightness_close);
