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

#include "baking.h"
#include "heater.h"

LOG_MODULE_REGISTER(oven_app, CONFIG_OVEN_LOG_LEVEL);

#define DEFAULT_MINUTES 30
#define MAX_MINUTES     120
#define TARGET_STEP     10

/* Width of the mark for the target, in pixels */
#define MARK_WIDTH 4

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
	lv_obj_t *mark;
	/* What the page shows. It starts with 0, and the oven never has these values. */
	int shown_temperature;
	int shown_target;
	int shown_left;
};

struct timer_page {
	const struct reins_page_context *ctx;
	struct oven *oven;
	lv_obj_t *minutes;
	/* The text of the button that starts or stops */
	lv_obj_t *start;
	bool baking;
	/* The id of the question whether to stop, or 0 */
	int question;
	/* Baking time when the page was opened */
	int old_minutes;
};

REINS_TEXT_DEFINE(oven_title, "Oven");
REINS_TEXT_DEFINE(timer_title, "Timer");
REINS_TEXT_DEFINE(stop_title, "Stop baking?");
REINS_TEXT_DEFINE(stop_text, "The oven forgets the time that is left.");
REINS_TEXT_DEFINE(stop_yes, "Stop");
REINS_TEXT_DEFINE(stop_no, "Go on");
REINS_TEXT_DEFINE(oven_start, "Start", "button that starts to bake");
REINS_TEXT_DEFINE(oven_stop, "Stop", "button that stops to bake");
REINS_TEXT_DEFINE(oven_back, "Back");
REINS_TEXT_DEFINE(oven_target, "Target %d °C", "target temperature");
REINS_TEXT_DEFINE(oven_left, "%d min left", "baking time that is left");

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

/* A button with a text, or with a string that is the same in all languages */
static lv_obj_t *add_button(lv_obj_t *parent, const char *string, const struct reins_text *text,
			    lv_event_cb_t clicked, void *data)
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

	if (text != NULL) {
		reins_lvgl_set_text(label, text);
	} else {
		lv_label_set_text(label, string);
	}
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

#ifdef CONFIG_REINS_SETTINGS
	/* The page formats some texts itself, so it formats them again in the new language. */
	if (channel == &reins_language_chan) {
		page->shown_target = -1;
		page->shown_left = -1;
		ret = show_baking(page);
		if (ret != 0) {
			return ret;
		}
		channel = &heater_channel;
	}
#endif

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

/* The settings are next to each other in one line. */
static lv_obj_t *add_settings(lv_obj_t *parent)
{
	lv_obj_t *row = lv_obj_create(parent);

	if (row != NULL) {
		lv_obj_remove_style_all(row);
		lv_obj_set_size(row, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
		lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
		lv_obj_set_style_pad_column(row, reins_lvgl_spacing(REINS_LVGL_SPACING_LARGE), 0);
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
		/* The mark has too little contrast to the filled part, so it has a dark edge. */
		lv_obj_set_style_outline_color(mark, reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND),
					       0);
		lv_obj_set_style_outline_width(mark, 1, 0);
		/* The right side of the mark is the target, so it is still visible at the end. */
		lv_obj_set_style_translate_x(mark, -MARK_WIDTH, 0);
	}

	return mark;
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
	page->mark = page->bar != NULL ? add_mark(page->bar) : NULL;
	cold = add_button(container, "-10", NULL, colder, NULL);
	timer = add_button(container, NULL, &timer_title, open_timer, NULL);
	hot = add_button(container, "+10", NULL, hotter, NULL);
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
	put_in_row(page->temperature, 0);
	put_in_row(settings, 1);
	put_in_row(page->bar, 2);
	put_button(cold, LV_GRID_ALIGN_START, 0, 3);
	put_button(timer, LV_GRID_ALIGN_CENTER, 1, 3);
	put_button(hot, LV_GRID_ALIGN_END, 2, 3);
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

static void back(lv_event_t *event)
{
	ARG_UNUSED(event);

	LOG_INF("Button Back");
	reins_back();
}

/* [confirm] */
static void stop_answered(int answer, void *user_data)
{
	struct timer_page *page = user_data;

	page->question = 0;
	if (answer == REINS_DIALOG_YES) {
		baking_stop();
	}
}

/* The dialog belongs to the page: it closes if the cook leaves the page. */
static void ask_to_stop(struct timer_page *page)
{
	const struct reins_dialog question = {
		.kind = REINS_DIALOG_CONFIRM,
		.title_id = &stop_title,
		.text_id = &stop_text,
		.yes_id = &stop_yes,
		.no_id = &stop_no,
		.answered = stop_answered,
		.user_data = page,
	};
	int ret = reins_dialog_open(page->ctx, &question);

	if (ret < 0) {
		LOG_WRN("No question (%d)", ret);
		return;
	}
	page->question = ret;
}
/* [confirm] */

static void start_or_stop(lv_event_t *event)
{
	struct timer_page *page = lv_event_get_user_data(event);

	if (page->baking) {
		LOG_INF("Button Stop");
		ask_to_stop(page);
	} else {
		LOG_INF("Button Start");
		baking_start(page->oven->minutes);
		reins_back();
	}
}

static int timer_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	struct timer_page *page = ctx->state;
	struct baking_status status;
	int ret = zbus_chan_read(channel, &status, K_NO_WAIT);

	if (ret != 0) {
		return ret;
	}

	page->baking = status.left > 0;
	reins_lvgl_set_text(page->start, page->baking ? &oven_stop : &oven_start);
	if (!page->baking && page->question > 0) {
		/* The baking time has run out, so there is nothing to ask any more. */
		(void)reins_dialog_close(page->question);
	}

	return 0;
}

static int timer_open(struct reins_page_context *ctx)
{
	static const int32_t rows[] = {LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_CONTENT,
				       LV_GRID_TEMPLATE_LAST};
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct timer_page *page = ctx->state;
	lv_obj_t *slider;
	lv_obj_t *button;
	lv_obj_t *start;

	page->ctx = ctx;
	page->oven = get_oven(ctx);
	page->old_minutes = page->oven->minutes;
	set_grid(container, rows);
	page->minutes = add_label(container, REINS_LVGL_FONT_LARGE, REINS_LVGL_COLOR_TEXT);
	slider = lv_slider_create(container);
	button = add_button(container, NULL, &oven_back, back, NULL);
	start = add_button(container, NULL, &oven_start, start_or_stop, page);
	if (page->minutes == NULL || slider == NULL || button == NULL || start == NULL) {
		return -ENOMEM;
	}
	page->start = lv_obj_get_child(start, 0);
	reins_lvgl_set_id(start, "start");

	reins_lvgl_set_id(page->minutes, "baking-time");
	reins_lvgl_set_id(slider, "baking-time-control");

	lv_label_set_text_fmt(page->minutes, "%d min", page->oven->minutes);
	lv_obj_set_width(slider, LV_PCT(100));
	put_in_row(page->minutes, 0);
	put_in_row(slider, 1);
	put_button(button, LV_GRID_ALIGN_START, 0, 2);
	put_button(start, LV_GRID_ALIGN_END, 2, 2);
	lv_slider_set_range(slider, 1, MAX_MINUTES);
	lv_slider_set_value(slider, page->oven->minutes, LV_ANIM_OFF);
	lv_obj_add_event_cb(slider, slider_moved, LV_EVENT_VALUE_CHANGED, page);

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
REINS_PAGE_WATCH(oven, main, baking_channel);
#ifdef CONFIG_REINS_SETTINGS
REINS_PAGE_WATCH(oven, main, reins_language_chan);
#endif
REINS_PAGE_DEFINE(oven, timer, &timer_title, struct timer_page, .open = timer_open,
		  .update = timer_update, .close = timer_close);
REINS_PAGE_WATCH(oven, timer, baking_channel);
