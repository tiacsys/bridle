/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The timer page sets the baking time with a slider, and starts or stops to bake. The presenter
 * decides what to show and what to do. This is the view: it creates the widgets, does what the
 * presenter says, and tells it what the cook does.
 */

#include <errno.h>

#include <zephyr/kernel.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

#include "oven_app.h"
#include "oven_widgets.h"
#include "service/baking.h"
#include "timer_presenter.h"

struct timer_view {
	lv_obj_t *minutes;
	lv_obj_t *slider;
	/* The text of the button that starts or stops */
	lv_obj_t *start;
};

struct timer_page {
	struct timer_view view;
	struct timer_presenter presenter;
};

void timer_view_show_minutes(struct timer_view *view, int minutes)
{
	lv_label_set_text_fmt(view->minutes, "%d min", minutes);
	lv_slider_set_value(view->slider, minutes, LV_ANIM_OFF);
}

void timer_view_show_button(struct timer_view *view, const struct reins_text *text)
{
	reins_lvgl_set_text(view->start, text);
}

static void slider_moved(lv_event_t *event)
{
	timer_presenter_set_minutes(lv_event_get_user_data(event),
				    lv_slider_get_value(lv_event_get_target_obj(event)));
}

static void start_or_stop(lv_event_t *event)
{
	timer_presenter_start_or_stop(lv_event_get_user_data(event));
}

static void back(lv_event_t *event)
{
	timer_presenter_back(lv_event_get_user_data(event));
}

static int timer_open(struct reins_page_context *ctx)
{
	static const int32_t rows[] = {LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_CONTENT,
				       LV_GRID_TEMPLATE_LAST};
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct timer_page *page = ctx->state;
	struct timer_view *view = &page->view;
	lv_obj_t *buttons;
	lv_obj_t *button;
	lv_obj_t *start;

	oven_set_grid(container, rows);
	view->minutes = oven_add_label(container, REINS_LVGL_FONT_LARGE, REINS_LVGL_COLOR_TEXT);
	view->slider = lv_slider_create(container);
	buttons = oven_add_line(container, LV_FLEX_ALIGN_SPACE_EVENLY);
	if (buttons == NULL) {
		return -ENOMEM;
	}
	button = oven_add_button(buttons, NULL, &oven_back, back, &page->presenter);
	/* The presenter sets the text. */
	start = oven_add_button(buttons, "", NULL, start_or_stop, &page->presenter);
	if (view->minutes == NULL || view->slider == NULL || button == NULL || start == NULL) {
		return -ENOMEM;
	}
	view->start = lv_obj_get_child(start, 0);

	/* The stories find the elements by these ids. */
	reins_lvgl_set_id(view->minutes, "baking-time");
	reins_lvgl_set_id(view->slider, "baking-time-control");
	reins_lvgl_set_id(start, "start");

	lv_obj_set_width(view->slider, LV_PCT(100));
	oven_put_in_row(view->minutes, 0);
	oven_put_in_row(view->slider, 1);
	oven_put_in_row(buttons, 2);
	lv_slider_set_range(view->slider, OVEN_MINUTES_MIN, OVEN_MINUTES_MAX);
	timer_presenter_init(&page->presenter, view, ctx);
	lv_obj_add_event_cb(view->slider, slider_moved, LV_EVENT_VALUE_CHANGED, &page->presenter);

	return 0;
}

static int timer_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	struct timer_page *page = ctx->state;
	struct baking_status status;
	int ret = zbus_chan_read(channel, &status, K_NO_WAIT);

	if (ret != 0) {
		return ret;
	}
	timer_presenter_update(&page->presenter, &status);

	return 0;
}

static void timer_close(struct reins_page_context *ctx)
{
	struct timer_page *page = ctx->state;

	timer_presenter_close(&page->presenter);
}

REINS_PAGE_DEFINE(oven, timer, &timer_title, struct timer_page, .open = timer_open,
		  .update = timer_update, .close = timer_close);
REINS_PAGE_WATCH(oven, timer, baking_channel);
