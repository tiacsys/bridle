/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The timer page with buttons that make the baking time shorter and longer. This is another
 * version of timer_slider.c with the same presenter, for a display that is too small for a
 * slider, or for a device with few keys. A button that a finger holds goes on, but a key or an
 * encoder makes one step for each press.
 */

#include <errno.h>

#include <zephyr/kernel.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

#include "oven_app.h"
#include "oven_widgets.h"
#include "service/baking.h"
#include "timer_presenter.h"

/* With 240 pixels, the longest baking time and the frame of the focus still fit between them. */
#define BUTTON_WIDTH LV_PCT(18)

struct timer_view {
	lv_obj_t *minutes;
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
}

void timer_view_show_button(struct timer_view *view, const struct reins_text *text)
{
	reins_lvgl_set_text(view->start, text);
}

static void shorter(lv_event_t *event)
{
	timer_presenter_shorter(lv_event_get_user_data(event));
}

static void longer(lv_event_t *event)
{
	timer_presenter_longer(lv_event_get_user_data(event));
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
	static const int32_t rows[] = {LV_GRID_CONTENT, LV_GRID_CONTENT, LV_GRID_TEMPLATE_LAST};
	lv_obj_t *container = reins_lvgl_container(ctx);
	struct timer_page *page = ctx->state;
	struct timer_view *view = &page->view;
	lv_obj_t *less;
	lv_obj_t *more;
	lv_obj_t *buttons;
	lv_obj_t *button;
	lv_obj_t *start;

	/* The focus moves in this order. */
	oven_set_grid(container, rows);
	less = oven_add_repeat_button(container, "-", shorter, &page->presenter);
	view->minutes = oven_add_label(container, REINS_LVGL_FONT_LARGE, REINS_LVGL_COLOR_TEXT);
	more = oven_add_repeat_button(container, "+", longer, &page->presenter);
	buttons = oven_add_line(container, LV_FLEX_ALIGN_SPACE_EVENLY);
	if (buttons == NULL) {
		return -ENOMEM;
	}
	button = oven_add_button(buttons, NULL, &oven_back, back, &page->presenter);
	/* The presenter sets the text. */
	start = oven_add_button(buttons, "", NULL, start_or_stop, &page->presenter);
	if (less == NULL || view->minutes == NULL || more == NULL || button == NULL ||
	    start == NULL) {
		return -ENOMEM;
	}
	view->start = lv_obj_get_child(start, 0);

	/* The stories find the elements by these ids. */
	reins_lvgl_set_id(less, "shorter");
	reins_lvgl_set_id(view->minutes, "baking-time");
	reins_lvgl_set_id(more, "longer");
	reins_lvgl_set_id(start, "start");

	lv_obj_set_width(less, BUTTON_WIDTH);
	lv_obj_set_width(more, BUTTON_WIDTH);
	oven_put_button(less, LV_GRID_ALIGN_START, 0, 0);
	oven_put_in_row(view->minutes, 0);
	oven_put_button(more, LV_GRID_ALIGN_END, 2, 0);
	oven_put_in_row(buttons, 1);
	timer_presenter_init(&page->presenter, view, ctx);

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
