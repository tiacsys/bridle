/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The main page shows the temperature, and two buttons change the target. It only shows what the
 * heater does, and passes on what the user wants.
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

#include "oven_app.h"
#include "oven_widgets.h"
#include "service/baking.h"
#include "service/heater.h"

LOG_MODULE_DECLARE(oven_app, CONFIG_OVEN_LOG_LEVEL);

#define TARGET_STEP 10

/* With 240 pixels, the temperature and the frame of the focus still fit between them. */
#define BUTTON_WIDTH LV_PCT(23)

struct main_page {
	const struct oven *oven;
	lv_obj_t *temperature;
	lv_obj_t *target;
	lv_obj_t *minutes;
	lv_obj_t *bar;
	lv_obj_t *mark;
	/* What the page shows. It starts with 0, and the oven never has these values. */
	int shown_temperature;
	int shown_target;
	int shown_left;
};

REINS_TEXT_DEFINE(oven_target, "Target %d °C", "target temperature");
REINS_TEXT_DEFINE(oven_left, "%d min left", "baking time that is left");

/* The time that is left while something bakes, otherwise the time that the cook has set */
static int show_baking(struct main_page *page)
{
	struct baking_status status;
	int ret = zbus_chan_read(&baking_channel, &status, K_NO_WAIT);

	if (ret != 0) {
		return ret;
	}

	if (status.left != page->shown_left) {
		page->shown_left = status.left;
		if (status.left > 0) {
			lv_label_set_text_fmt(page->minutes, reins_text(&oven_left), status.left);
		} else {
			lv_label_set_text_fmt(page->minutes, "%d min", page->oven->minutes);
		}
	}

	return 0;
}

static int main_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	struct main_page *page = ctx->state;
	struct heater_status status;
	int ret;

	/* The page formats some texts itself, so it formats them again in the new language. */
	if (reins_is_language_chan(channel)) {
		page->shown_target = -1;
		page->shown_left = -1;
		ret = show_baking(page);
		if (ret != 0) {
			return ret;
		}
		channel = &heater_channel;
	}

	if (channel == &baking_channel) {
		return show_baking(page);
	}

	ret = zbus_chan_read(channel, &status, K_NO_WAIT);
	if (ret != 0) {
		return ret;
	}

	/* LVGL also draws a label again if its text is the same. */
	if (status.temperature != page->shown_temperature) {
		page->shown_temperature = status.temperature;
		lv_label_set_text_fmt(page->temperature, "%d °C", status.temperature);
		lv_bar_set_value(page->bar, status.temperature, LV_ANIM_OFF);
	}
	if (status.target != page->shown_target) {
		page->shown_target = status.target;
		lv_label_set_text_fmt(page->target, reins_text(&oven_target), status.target);
		lv_obj_set_x(page->mark, lv_pct(status.target * 100 / HEATER_TARGET_MAX));
	}

	return 0;
}

/* The heater answers with a new status, and main_update() shows it. */
static void colder(lv_event_t *event)
{
	ARG_UNUSED(event);

	LOG_INF("Button -%d", TARGET_STEP);
	heater_set_target(heater_target() - TARGET_STEP);
}

static void hotter(lv_event_t *event)
{
	ARG_UNUSED(event);

	LOG_INF("Button +%d", TARGET_STEP);
	heater_set_target(heater_target() + TARGET_STEP);
}

static void open_timer(lv_event_t *event)
{
	ARG_UNUSED(event);

	LOG_INF("Button Timer");
	reins_open("oven/timer", NULL, 0);
}

static int main_open(struct reins_page_context *ctx)
{
	static const int32_t rows[] = {LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_CONTENT,
				       LV_GRID_CONTENT, LV_GRID_TEMPLATE_LAST};
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct main_page *page = ctx->state;
	lv_obj_t *settings;
	lv_obj_t *buttons;
	lv_obj_t *cold;
	lv_obj_t *timer;
	lv_obj_t *hot;

	page->oven = REINS_APP_STATE(oven, ctx);
	oven_set_grid(container, rows);
	/* The focus moves in this order. */
	cold = oven_add_button(container, "-10", NULL, colder, NULL);
	page->temperature = oven_add_label(container, REINS_LVGL_FONT_LARGE, REINS_LVGL_COLOR_TEXT);
	hot = oven_add_button(container, "+10", NULL, hotter, NULL);
	settings = oven_add_line(container, LV_FLEX_ALIGN_CENTER);
	buttons = oven_add_line(container, LV_FLEX_ALIGN_CENTER);
	if (settings == NULL || buttons == NULL) {
		return -ENOMEM;
	}
	page->target = oven_add_label(settings, REINS_LVGL_FONT_SMALL, REINS_LVGL_COLOR_TEXT_MUTED);
	page->minutes =
		oven_add_label(settings, REINS_LVGL_FONT_SMALL, REINS_LVGL_COLOR_TEXT_MUTED);
	page->bar = lv_bar_create(container);
	page->mark = page->bar != NULL ? oven_add_mark(page->bar) : NULL;
	timer = oven_add_button(buttons, NULL, &timer_title, open_timer, NULL);
	if (page->temperature == NULL || page->target == NULL || page->minutes == NULL ||
	    page->mark == NULL || cold == NULL || timer == NULL || hot == NULL) {
		/* Reins deletes the widgets that were created. */
		return -ENOMEM;
	}

	/* The stories find the elements by these ids. */
	reins_lvgl_set_id(page->temperature, "temperature");
	reins_lvgl_set_id(page->bar, "temperature-bar");
	reins_lvgl_set_id(page->mark, "target-mark");
	reins_lvgl_set_id(page->target, "target");
	reins_lvgl_set_id(page->minutes, "baking-time");
	reins_lvgl_set_id(cold, "colder");
	reins_lvgl_set_id(timer, "open-timer");
	reins_lvgl_set_id(hot, "hotter");

	lv_bar_set_range(page->bar, 0, HEATER_TARGET_MAX);
	lv_obj_set_size(page->bar, LV_PCT(100), 12);
	lv_obj_set_width(cold, BUTTON_WIDTH);
	lv_obj_set_width(hot, BUTTON_WIDTH);
	lv_obj_set_style_pad_hor(cold, 0, 0);
	lv_obj_set_style_pad_hor(hot, 0, 0);
	oven_put_button(cold, LV_GRID_ALIGN_START, 0, 0);
	oven_put_in_row(page->temperature, 0);
	oven_put_button(hot, LV_GRID_ALIGN_END, 2, 0);
	oven_put_in_row(settings, 1);
	oven_put_in_row(page->bar, 2);
	oven_put_in_row(buttons, 3);
	lv_label_set_text_static(page->temperature, "--");
	lv_label_set_text_static(page->target, "--");
	lv_label_set_text_fmt(page->minutes, "%d min", page->oven->minutes);

	return 0;
}

REINS_PAGE_DEFINE(oven, main, &oven_title, struct main_page, .open = main_open,
		  .update = main_update);
REINS_PAGE_WATCH(oven, main, heater_channel);
REINS_PAGE_WATCH(oven, main, baking_channel);
REINS_PAGE_WATCH_LANGUAGE(oven, main);
