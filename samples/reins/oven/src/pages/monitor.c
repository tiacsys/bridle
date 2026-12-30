/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * An app that only watches the oven: the temperature, what the heater does, and a curve of
 * the last minute. It does not know the oven app, both only know the heater.
 *
 * The presenter decides what to show. This is the view: it creates the widgets and does what
 * the presenter says. It also registers the app.
 */

#include <errno.h>
#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>
#include <reins_icons.h>

#include "service/heater.h"
#include "monitor_presenter.h"

LOG_MODULE_REGISTER(monitor_app, CONFIG_MONITOR_LOG_LEVEL);

/* One line for every 50 °C, including the one at the bottom and the one at the top */
#define CURVE_LINES (HEATER_TARGET_MAX / 50 + 1)

/*
 * More widget memory than the page needs. LVGL does not check all of its allocations, so the
 * page asks before it creates its widgets.
 */
#define WIDGET_MEMORY (sizeof(void *) > 4 ? 5120 : 3584)

struct monitor_view {
	lv_obj_t *temperature;
	lv_obj_t *state;
	lv_obj_t *curve;
	lv_chart_series_t *series;
	/* LVGL draws the curve from these values. The oldest one is not always the first. */
	int32_t points[MONITOR_CURVE_POINTS];
};

/* The curve is in the page state, so it starts again each time the page opens. */
struct monitor_page {
	struct monitor_view view;
	struct monitor_presenter presenter;
};

REINS_TEXT_DEFINE(monitor_title, "Monitor");
REINS_TEXT_DEFINE(monitor_past, "60 s ago", "at the start of the curve");
REINS_TEXT_DEFINE(monitor_now, "Now", "at the end of the curve");

void monitor_view_show_temperature(struct monitor_view *view, const char *text)
{
	lv_label_set_text(view->temperature, text);
}

void monitor_view_show_state(struct monitor_view *view, const struct reins_text *text)
{
	reins_lvgl_set_text(view->state, text);
}

void monitor_view_extend_curve(struct monitor_view *view, int temperature, int points)
{
	for (; points > 0; points--) {
		lv_chart_set_next_value(view->curve, view->series, temperature);
	}
}

/* A line of the page with a text at each end. */
static int add_texts(lv_obj_t *parent, lv_obj_t **start, lv_obj_t **end)
{
	lv_obj_t *row = lv_obj_create(parent);

	if (row == NULL) {
		return -ENOMEM;
	}

	lv_obj_remove_style_all(row);
	lv_obj_set_size(row, LV_PCT(100), LV_SIZE_CONTENT);
	/* If a language needs longer texts, the second one gets a row of its own. */
	lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW_WRAP);
	lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
			      LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_text_font(row, reins_lvgl_font(REINS_LVGL_FONT_SMALL), 0);
	lv_obj_set_style_text_color(row, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED), 0);

	*start = lv_label_create(row);
	*end = lv_label_create(row);

	return *start != NULL && *end != NULL ? 0 : -ENOMEM;
}

static int add_curve(struct monitor_view *view, lv_obj_t *parent)
{
	lv_obj_t *curve = lv_chart_create(parent);
	lv_obj_t *top;

	if (curve == NULL) {
		return -ENOMEM;
	}

	view->curve = curve;
	view->series = lv_chart_add_series(curve, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY),
					   LV_CHART_AXIS_PRIMARY_Y);
	/* Says how hot the highest line is. */
	top = lv_label_create(curve);
	if (view->series == NULL || top == NULL) {
		return -ENOMEM;
	}
	lv_label_set_text_fmt(top, "%d °C", HEATER_TARGET_MAX);
	lv_obj_set_style_text_font(top, reins_lvgl_font(REINS_LVGL_FONT_SMALL), 0);
	lv_obj_set_style_text_color(top, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED), 0);

	/* No value yet, LVGL leaves these points out. */
	ARRAY_FOR_EACH_PTR(view->points, point) {
		*point = LV_CHART_POINT_NONE;
	}
	lv_chart_set_series_ext_y_array(curve, view->series, view->points);
	lv_chart_set_point_count(curve, MONITOR_CURVE_POINTS);
	lv_chart_set_axis_range(curve, LV_CHART_AXIS_PRIMARY_Y, 0, HEATER_TARGET_MAX);
	lv_chart_set_div_line_count(curve, CURVE_LINES, 0);

	lv_obj_set_width(curve, LV_PCT(100));
	lv_obj_set_flex_grow(curve, 1);
	lv_obj_set_style_bg_color(curve, reins_lvgl_color(REINS_LVGL_COLOR_SURFACE), 0);
	lv_obj_set_style_border_width(curve, 0, 0);
	lv_obj_set_style_line_color(curve, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED), 0);
	lv_obj_set_style_line_opa(curve, LV_OPA_30, 0);
	/* Only a line, without a dot for each point */
	lv_obj_set_style_size(curve, 0, 0, LV_PART_INDICATOR);

	return 0;
}

static int monitor_open(struct reins_page_context *ctx)
{
	struct monitor_page *page = ctx->state;
	struct monitor_view *view = &page->view;
	lv_obj_t *content;
	lv_obj_t *past;
	lv_obj_t *now;

	if (!reins_lvgl_has_memory(WIDGET_MEMORY)) {
		return -ENOMEM;
	}

	content = reins_layout_content(ctx, NULL, 0);
	if (content == NULL || add_texts(content, &view->temperature, &view->state) != 0 ||
	    add_curve(view, content) != 0 || add_texts(content, &past, &now) != 0) {
		return -ENOMEM;
	}

	lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_style_pad_row(content, reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL), 0);
	lv_obj_set_style_text_font(view->temperature, reins_lvgl_font(REINS_LVGL_FONT_LARGE), 0);
	lv_obj_set_style_text_color(view->temperature, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), 0);
	lv_obj_set_style_text_font(view->state, reins_lvgl_font(REINS_LVGL_FONT_NORMAL), 0);

	lv_label_set_text_static(view->temperature, "--");
	lv_label_set_text_static(view->state, "--");
	reins_lvgl_set_text(past, &monitor_past);
	reins_lvgl_set_text(now, &monitor_now);

	reins_lvgl_set_id(view->temperature, "temperature");
	reins_lvgl_set_id(view->state, "state");
	reins_lvgl_set_id(view->curve, "curve");

	monitor_presenter_init(&page->presenter, view);

	return 0;
}

static int monitor_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	struct monitor_page *page = ctx->state;
	struct heater_status status;
	int ret = zbus_chan_read(channel, &status, K_NO_WAIT);

	if (ret != 0) {
		return ret;
	}
	LOG_DBG("%d °C, state %d", status.temperature, status.state);
	monitor_presenter_update(&page->presenter, &status);

	return 0;
}

REINS_APP_DEFINE(monitor, &monitor_title, "main", struct reins_no_state,
		 .order = CONFIG_MONITOR_ORDER, .hidden = IS_ENABLED(CONFIG_MONITOR_HIDDEN),
		 .icon = &icon_data_trending);
REINS_PAGE_DEFINE(monitor, main, &monitor_title, struct monitor_page, .open = monitor_open,
		  .update = monitor_update);
REINS_PAGE_WATCH(monitor, main, heater_channel);
