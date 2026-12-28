/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The app only shows what the heater does, and passes on what the user wants.
 * Its main page shows the temperature, a second page sets the baking time.
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

#include "heater.h"

LOG_MODULE_REGISTER(oven_app);

#define DEFAULT_MINUTES 30
#define MAX_MINUTES     120
#define TARGET_STEP     10

/* Space on the left and the right side of a page, in pixels */
#define MARGIN 20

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
	lv_timer_t *timer;
};

struct timer_page {
	struct oven *oven;
	lv_obj_t *minutes;
};

REINS_TEXT_DEFINE(oven_title, "Oven");
REINS_TEXT_DEFINE(timer_title, "Timer");

/*
 * The parts of a page are below each other and share the height, so they fit on small displays,
 * too. The buttons are in the last row.
 */
static void set_grid(lv_obj_t *container, const int32_t *rows)
{
	static const int32_t columns[] = {LV_GRID_FR(1), LV_GRID_FR(1), LV_GRID_FR(1),
					  LV_GRID_TEMPLATE_LAST};

	lv_obj_set_grid_dsc_array(container, columns, rows);
	lv_obj_set_grid_align(container, LV_GRID_ALIGN_START, LV_GRID_ALIGN_SPACE_EVENLY);
	lv_obj_set_style_pad_hor(container, MARGIN, 0);
	lv_obj_set_style_pad_gap(container, 0, 0);
}

/* A part that has a whole row */
static void put_in_row(lv_obj_t *obj, int row)
{
	lv_obj_set_grid_cell(obj, LV_GRID_ALIGN_CENTER, 0, 3, LV_GRID_ALIGN_CENTER, row, 1);
}

static void put_button(lv_obj_t *button, lv_grid_align_t side, int column, int row)
{
	lv_obj_set_grid_cell(button, side, column, 1, LV_GRID_ALIGN_CENTER, row, 1);
}

static lv_obj_t *add_label(lv_obj_t *parent, enum reins_lvgl_font_role font,
			   enum reins_lvgl_color_role color)
{
	lv_obj_t *label = lv_label_create(parent);

	if (label != NULL) {
		lv_obj_set_style_text_font(label, reins_lvgl_font(font), 0);
		lv_obj_set_style_text_color(label, reins_lvgl_color(color), 0);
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

static void main_show(struct main_page *page)
{
	struct heater_status status;

	/* The timer comes again soon if somebody else uses the channel. */
	if (zbus_chan_read(&heater_channel, &status, K_NO_WAIT) != 0) {
		return;
	}

	lv_label_set_text_fmt(page->temperature, "%d °C", status.temperature);
	lv_label_set_text_fmt(page->target, "Target %d °C", heater_target());
	lv_label_set_text_fmt(page->minutes, "%d min", page->oven->minutes);
	lv_bar_set_value(page->bar, status.temperature, LV_ANIM_OFF);
}

static void refresh(lv_timer_t *timer)
{
	main_show(lv_timer_get_user_data(timer));
}

static void colder(lv_event_t *event)
{
	struct main_page *page = lv_event_get_user_data(event);

	LOG_INF("Button -%d", TARGET_STEP);
	heater_set_target(heater_target() - TARGET_STEP);
	main_show(page);
}

static void hotter(lv_event_t *event)
{
	struct main_page *page = lv_event_get_user_data(event);

	LOG_INF("Button +%d", TARGET_STEP);
	heater_set_target(heater_target() + TARGET_STEP);
	main_show(page);
}

static void open_timer(lv_event_t *event)
{
	ARG_UNUSED(event);

	LOG_INF("Button Timer");
	reins_open("oven/timer", NULL, 0);
}

/* The settings are next to each other in one line. */
static lv_obj_t *add_settings(lv_obj_t *parent)
{
	lv_obj_t *row = lv_obj_create(parent);

	if (row != NULL) {
		lv_obj_remove_style_all(row);
		lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
		lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
		lv_obj_set_style_pad_column(row, 16, 0);
	}

	return row;
}

static int main_open(struct reins_page_context *ctx)
{
	static const int32_t rows[] = {LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_CONTENT,
				       LV_GRID_CONTENT, LV_GRID_TEMPLATE_LAST};
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct main_page *page = ctx->state;
	lv_obj_t *settings;
	lv_obj_t *cold;
	lv_obj_t *timer;
	lv_obj_t *hot;

	page->oven = get_oven(ctx);
	set_grid(container, rows);
	page->temperature = add_label(container, REINS_LVGL_FONT_LARGE, REINS_LVGL_COLOR_TEXT);
	settings = add_settings(container);
	if (settings == NULL) {
		return -ENOMEM;
	}
	page->target = add_label(settings, REINS_LVGL_FONT_SMALL, REINS_LVGL_COLOR_TEXT_MUTED);
	page->minutes = add_label(settings, REINS_LVGL_FONT_SMALL, REINS_LVGL_COLOR_TEXT_MUTED);
	page->bar = lv_bar_create(container);
	cold = add_button(container, "-10", colder, page);
	timer = add_button(container, "Timer", open_timer, page);
	hot = add_button(container, "+10", hotter, page);
	if (page->temperature == NULL || page->target == NULL || page->minutes == NULL ||
	    page->bar == NULL || cold == NULL || timer == NULL || hot == NULL) {
		/* Reins deletes the widgets that were created. */
		return -ENOMEM;
	}

	/* The stories find the elements by these ids. */
	reins_lvgl_set_id(page->temperature, "temperature");
	reins_lvgl_set_id(page->bar, "temperature-bar");
	reins_lvgl_set_id(page->target, "target");
	reins_lvgl_set_id(page->minutes, "baking-time");
	reins_lvgl_set_id(cold, "colder");
	reins_lvgl_set_id(timer, "open-timer");
	reins_lvgl_set_id(hot, "hotter");

	lv_bar_set_range(page->bar, 0, HEATER_TARGET_MAX);
	lv_obj_set_size(page->bar, LV_PCT(100), 12);
	put_in_row(page->temperature, 0);
	put_in_row(settings, 1);
	put_in_row(page->bar, 2);
	put_button(cold, LV_GRID_ALIGN_START, 0, 3);
	put_button(timer, LV_GRID_ALIGN_CENTER, 1, 3);
	put_button(hot, LV_GRID_ALIGN_END, 2, 3);
	main_show(page);

	/*
	 * Not a widget, so main_close() has to delete it. It comes last, because
	 * main_close() is not called if the page does not open.
	 */
	page->timer = lv_timer_create(refresh, 200, page);

	return page->timer != NULL ? 0 : -ENOMEM;
}

static void main_close(struct reins_page_context *ctx)
{
	struct main_page *page = ctx->state;

	lv_timer_delete(page->timer);
}

static void slider_moved(lv_event_t *event)
{
	struct timer_page *page = lv_event_get_user_data(event);

	page->oven->minutes = lv_slider_get_value(lv_event_get_target_obj(event));
	lv_label_set_text_fmt(page->minutes, "%d min", page->oven->minutes);
}

/* Only once, and not for every value on the way */
static void slider_released(lv_event_t *event)
{
	struct timer_page *page = lv_event_get_user_data(event);

	LOG_INF("Baking time %d min", page->oven->minutes);
}

static void back(lv_event_t *event)
{
	ARG_UNUSED(event);

	LOG_INF("Button Back");
	reins_back();
}

static int timer_open(struct reins_page_context *ctx)
{
	static const int32_t rows[] = {LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_CONTENT,
				       LV_GRID_TEMPLATE_LAST};
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct timer_page *page = ctx->state;
	lv_obj_t *slider;
	lv_obj_t *button;

	page->oven = get_oven(ctx);
	set_grid(container, rows);
	page->minutes = add_label(container, REINS_LVGL_FONT_LARGE, REINS_LVGL_COLOR_TEXT);
	slider = lv_slider_create(container);
	button = add_button(container, "Back", back, NULL);
	if (page->minutes == NULL || slider == NULL || button == NULL) {
		return -ENOMEM;
	}

	reins_lvgl_set_id(page->minutes, "baking-time");
	reins_lvgl_set_id(slider, "baking-time-control");

	lv_label_set_text_fmt(page->minutes, "%d min", page->oven->minutes);
	lv_obj_set_width(slider, LV_PCT(100));
	put_in_row(page->minutes, 0);
	put_in_row(slider, 1);
	put_button(button, LV_GRID_ALIGN_START, 0, 2);
	lv_slider_set_range(slider, 1, MAX_MINUTES);
	lv_slider_set_value(slider, page->oven->minutes, LV_ANIM_OFF);
	lv_obj_add_event_cb(slider, slider_moved, LV_EVENT_VALUE_CHANGED, page);
	lv_obj_add_event_cb(slider, slider_released, LV_EVENT_RELEASED, page);

	return 0;
}

REINS_APP_DEFINE(oven, &oven_title, "main", struct oven);
REINS_PAGE_DEFINE(oven, main, &oven_title, struct main_page, .open = main_open,
		  .close = main_close);
REINS_PAGE_DEFINE(oven, timer, &timer_title, struct timer_page, .open = timer_open);
