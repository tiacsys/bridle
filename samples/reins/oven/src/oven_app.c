/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The app only shows what the heater does, and passes on what the user wants.
 * Its main page shows the temperature, a second page sets the baking time.
 */

#include <errno.h>
#include <stdbool.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

#include "heater.h"

LOG_MODULE_REGISTER(oven_app, CONFIG_OVEN_LOG_LEVEL);

#define DEFAULT_MINUTES 30
#define MAX_MINUTES     120
#define TARGET_STEP     10

/* Width of the mark for the target, in pixels */
#define MARK_WIDTH 4

/* App state, it survives page changes. */
struct oven {
	/* 0 means that the user has not set it yet. */
	int minutes;
};

struct main_page {
	struct oven *oven;
	lv_obj_t *temperature;
	lv_obj_t *target;
	lv_obj_t *minutes;
	lv_obj_t *bar;
	lv_obj_t *mark;
};

struct timer_page {
	struct oven *oven;
	lv_obj_t *minutes;
	/* Baking time when the page was opened */
	int old_minutes;
};

REINS_TEXT_DEFINE(oven_title, "Oven");
REINS_TEXT_DEFINE(timer_title, "Timer");

static lv_obj_t *add_label(lv_obj_t *parent, enum reins_lvgl_font_role font,
			   enum reins_lvgl_color_role color, int y)
{
	lv_obj_t *label = lv_label_create(parent);

	if (label != NULL) {
		lv_obj_set_style_text_font(label, reins_lvgl_font(font), 0);
		lv_obj_set_style_text_color(label, reins_lvgl_color(color), 0);
		lv_obj_align(label, LV_ALIGN_TOP_MID, 0, y);
	}

	return label;
}

static lv_obj_t *add_button(lv_obj_t *parent, const char *text, lv_event_cb_t clicked, void *data)
{
	lv_obj_t *button = lv_button_create(parent);
	lv_obj_t *label;

	if (button == NULL) {
		return NULL;
	}

	label = lv_label_create(button);
	if (label == NULL) {
		return NULL;
	}

	lv_label_set_text(label, text);
	lv_obj_center(label);
	lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, data);

	return button;
}

/* Both pages call this, because each of them can be the first one. */
static struct oven *get_oven(const struct reins_page_context *ctx)
{
	struct oven *oven = ctx->app_state;

	if (oven->minutes == 0) {
		oven->minutes = DEFAULT_MINUTES;
	}

	return oven;
}

static int main_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	struct main_page *page = ctx->state;
	struct heater_status status;
	int ret = zbus_chan_read(channel, &status, K_NO_WAIT);

	if (ret != 0) {
		return ret;
	}

	lv_label_set_text_fmt(page->temperature, "%d °C", status.temperature);
	lv_label_set_text_fmt(page->target, "Target %d °C", status.target);
	lv_bar_set_value(page->bar, status.temperature, LV_ANIM_OFF);
	lv_obj_set_x(page->mark, lv_pct(status.target * 100 / HEATER_TARGET_MAX));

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

/* The settings are next to each other in one line. */
static lv_obj_t *add_settings(lv_obj_t *parent, int y)
{
	lv_obj_t *row = lv_obj_create(parent);

	if (row != NULL) {
		lv_obj_remove_style_all(row);
		lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
		lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
		lv_obj_set_style_pad_column(row, 16, 0);
		lv_obj_align(row, LV_ALIGN_TOP_MID, 0, y);
	}

	return row;
}

/* A line across the bar at the target temperature, so the cook sees how far the oven is. */
static lv_obj_t *add_mark(lv_obj_t *bar)
{
	lv_obj_t *mark = lv_obj_create(bar);

	if (mark != NULL) {
		lv_obj_remove_style_all(mark);
		lv_obj_set_size(mark, MARK_WIDTH, LV_PCT(100));
		lv_obj_set_style_bg_color(mark, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), 0);
		lv_obj_set_style_bg_opa(mark, LV_OPA_COVER, 0);
		/* The right side of the mark is the target, so it is still visible at the end. */
		lv_obj_set_style_translate_x(mark, -MARK_WIDTH, 0);
	}

	return mark;
}

static int main_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct main_page *page = ctx->state;
	lv_obj_t *settings;
	lv_obj_t *cold;
	lv_obj_t *timer;
	lv_obj_t *hot;

	page->oven = get_oven(ctx);
	page->temperature = add_label(container, REINS_LVGL_FONT_LARGE, REINS_LVGL_COLOR_TEXT, 28);
	settings = add_settings(container, 68);
	if (settings == NULL) {
		return -ENOMEM;
	}
	page->target = add_label(settings, REINS_LVGL_FONT_SMALL, REINS_LVGL_COLOR_TEXT_MUTED, 0);
	page->minutes = add_label(settings, REINS_LVGL_FONT_SMALL, REINS_LVGL_COLOR_TEXT_MUTED, 0);
	page->bar = lv_bar_create(container);
	page->mark = page->bar != NULL ? add_mark(page->bar) : NULL;
	cold = add_button(container, "-10", colder, NULL);
	timer = add_button(container, "Timer", open_timer, NULL);
	hot = add_button(container, "+10", hotter, NULL);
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
	lv_obj_set_size(page->bar, LV_PCT(80), 12);
	lv_obj_align(page->bar, LV_ALIGN_CENTER, 0, -8);
	lv_obj_align(cold, LV_ALIGN_BOTTOM_LEFT, 20, -28);
	lv_obj_align(timer, LV_ALIGN_BOTTOM_MID, 0, -28);
	lv_obj_align(hot, LV_ALIGN_BOTTOM_RIGHT, -20, -28);
	lv_label_set_text_static(page->temperature, "--");
	lv_label_set_text_static(page->target, "--");
	lv_label_set_text_fmt(page->minutes, "%d min", page->oven->minutes);

	return 0;
}

static void slider_moved(lv_event_t *event)
{
	struct timer_page *page = lv_event_get_user_data(event);

	page->oven->minutes = lv_slider_get_value(lv_event_get_target_obj(event));
	lv_label_set_text_fmt(page->minutes, "%d min", page->oven->minutes);
}

/*
 * The timer page belongs to the main page. If something else has opened it directly, there is
 * no main page to go back to, but this is still where the user wants to be.
 */
static void leave_timer(const struct reins_page_context *ctx)
{
	if (ctx->depth > 1) {
		reins_back();
	} else {
		reins_replace("oven/main", NULL, 0);
	}
}

static void back(lv_event_t *event)
{
	LOG_INF("Button Back");
	leave_timer(lv_event_get_user_data(event));
}

static bool timer_action(struct reins_page_context *ctx, reins_action_t action)
{
	if (action != REINS_ACTION_BACK) {
		return false;
	}
	leave_timer(ctx);

	return true;
}

static int timer_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct timer_page *page = ctx->state;
	lv_obj_t *slider;
	lv_obj_t *button;

	page->oven = get_oven(ctx);
	page->old_minutes = page->oven->minutes;
	page->minutes = add_label(container, REINS_LVGL_FONT_LARGE, REINS_LVGL_COLOR_TEXT, 40);
	slider = lv_slider_create(container);
	button = add_button(container, "Back", back, ctx);
	if (page->minutes == NULL || slider == NULL || button == NULL) {
		return -ENOMEM;
	}

	reins_lvgl_set_id(page->minutes, "baking-time");
	reins_lvgl_set_id(slider, "baking-time-control");

	lv_label_set_text_fmt(page->minutes, "%d min", page->oven->minutes);
	lv_obj_set_width(slider, LV_PCT(80));
	lv_slider_set_range(slider, 1, MAX_MINUTES);
	lv_slider_set_value(slider, page->oven->minutes, LV_ANIM_OFF);
	lv_obj_center(slider);
	lv_obj_add_event_cb(slider, slider_moved, LV_EVENT_VALUE_CHANGED, page);
	lv_obj_align(button, LV_ALIGN_BOTTOM_LEFT, 20, -28);

	return 0;
}

/* Only here, because the user can end the change in many ways: with select, back or home. */
static void timer_close(struct reins_page_context *ctx)
{
	const struct timer_page *page = ctx->state;

	if (page->oven->minutes != page->old_minutes) {
		LOG_INF("Baking time %d min", page->oven->minutes);
	}
}

REINS_APP_DEFINE(oven, &oven_title, "main", struct oven, .order = CONFIG_OVEN_ORDER,
		 .hidden = IS_ENABLED(CONFIG_OVEN_HIDDEN));
REINS_PAGE_DEFINE(oven, main, &oven_title, struct main_page, .open = main_open,
		  .update = main_update);
REINS_PAGE_WATCH(oven, main, heater_channel);
REINS_PAGE_DEFINE(oven, timer, &timer_title, struct timer_page, .open = timer_open,
		  .action = timer_action, .close = timer_close);
