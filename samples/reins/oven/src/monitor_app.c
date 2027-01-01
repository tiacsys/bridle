/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * An app that only watches the oven: the temperature, what the heater does, and a curve of
 * the last minute. It does not know the oven app, both only know the heater.
 */

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "heater.h"

LOG_MODULE_REGISTER(monitor_app, CONFIG_MONITOR_LOG_LEVEL);

/* One point per second, from 60 seconds ago until now */
#define CURVE_SECONDS 60
#define CURVE_POINTS  (CURVE_SECONDS + 1)

/* One line for every 50 °C, including the one at the bottom and the one at the top */
#define CURVE_LINES (HEATER_TARGET_MAX / 50 + 1)

/*
 * More widget memory than the page needs. LVGL does not check all of its allocations, so the
 * page asks before it creates its widgets.
 */
#define WIDGET_MEMORY (sizeof(void *) > 4 ? 5120 : 3584)

/* The curve is in the page state, so it starts again each time the page opens. */
struct monitor_page {
	lv_obj_t *temperature;
	lv_obj_t *state;
	lv_obj_t *curve;
	lv_chart_series_t *series;
	/* LVGL draws the curve from these values. The oldest one is not always the first. */
	int32_t points[CURVE_POINTS];
	/* Time of the newest point in seconds since startup, or -1 if there is none */
	int64_t newest;
	/* What the labels show, after the first update */
	int shown_temperature;
	enum heater_state shown_state;
};

REINS_TEXT_DEFINE(monitor_title, "Monitor");
REINS_TEXT_DEFINE(monitor_off, "Off", "state of the heater");
REINS_TEXT_DEFINE(monitor_heating, "Heating", "state of the heater");
REINS_TEXT_DEFINE(monitor_holding, "Holding", "the oven has the target temperature");
REINS_TEXT_DEFINE(monitor_cooling, "Cooling", "state of the heater");
REINS_TEXT_DEFINE(monitor_past, "60 s ago", "at the start of the curve");
REINS_TEXT_DEFINE(monitor_now, "Now", "at the end of the curve");

static const struct reins_text *const states[] = {
	[HEATER_OFF] = &monitor_off,
	[HEATER_HEATING] = &monitor_heating,
	[HEATER_HOLDING] = &monitor_holding,
	[HEATER_COOLING] = &monitor_cooling,
};

/*
 * The heater publishes more often than once per second, and Reins can combine several changes
 * into one update. So the time of the message decides how many points are missing.
 */
static void extend_curve(struct monitor_page *page, const struct heater_status *status)
{
	int64_t second = status->time / MSEC_PER_SEC;
	int64_t missing = page->newest < 0 ? 1 : MIN(second - page->newest, CURVE_POINTS);

	for (; missing > 0; missing--) {
		lv_chart_set_next_value(page->curve, page->series, status->temperature);
	}
	page->newest = second;
}

static int monitor_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	struct monitor_page *page = ctx->state;
	struct heater_status status;
	bool first = page->newest < 0;
	int ret = zbus_chan_read(channel, &status, K_NO_WAIT);

	if (ret != 0) {
		return ret;
	}
	LOG_DBG("%d °C, state %d", status.temperature, status.state);

	/* LVGL also draws a label again if its text is the same. */
	if (first || status.temperature != page->shown_temperature) {
		page->shown_temperature = status.temperature;
		lv_label_set_text_fmt(page->temperature, "%d °C", status.temperature);
	}
	if (first || status.state != page->shown_state) {
		page->shown_state = status.state;
		reins_lvgl_set_text(page->state, states[status.state]);
	}
	extend_curve(page, &status);

	return 0;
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
	lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
	lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
			      LV_FLEX_ALIGN_CENTER);
	lv_obj_set_style_text_font(row, reins_lvgl_font(REINS_LVGL_FONT_SMALL), 0);
	lv_obj_set_style_text_color(row, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED), 0);

	*start = lv_label_create(row);
	*end = lv_label_create(row);

	return *start != NULL && *end != NULL ? 0 : -ENOMEM;
}

static int add_curve(struct monitor_page *page, lv_obj_t *parent)
{
	lv_obj_t *curve = lv_chart_create(parent);
	lv_obj_t *top;

	if (curve == NULL) {
		return -ENOMEM;
	}

	page->curve = curve;
	page->series = lv_chart_add_series(curve, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY),
					   LV_CHART_AXIS_PRIMARY_Y);
	/* Says how hot the highest line is. */
	top = lv_label_create(curve);
	if (page->series == NULL || top == NULL) {
		return -ENOMEM;
	}
	lv_label_set_text_fmt(top, "%d °C", HEATER_TARGET_MAX);
	lv_obj_set_style_text_font(top, reins_lvgl_font(REINS_LVGL_FONT_SMALL), 0);
	lv_obj_set_style_text_color(top, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED), 0);

	/* No value yet, LVGL leaves these points out. */
	ARRAY_FOR_EACH_PTR(page->points, point) {
		*point = LV_CHART_POINT_NONE;
	}
	page->newest = -1;
	lv_chart_set_series_ext_y_array(curve, page->series, page->points);
	lv_chart_set_point_count(curve, CURVE_POINTS);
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
	lv_obj_t *content;
	lv_obj_t *past;
	lv_obj_t *now;

	if (!reins_lvgl_has_memory(WIDGET_MEMORY)) {
		return -ENOMEM;
	}

	content = reins_layout_content(ctx, NULL, 0);
	if (content == NULL || add_texts(content, &page->temperature, &page->state) != 0 ||
	    add_curve(page, content) != 0 || add_texts(content, &past, &now) != 0) {
		return -ENOMEM;
	}

	lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_style_pad_row(content, reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL), 0);
	lv_obj_set_style_text_font(page->temperature, reins_lvgl_font(REINS_LVGL_FONT_LARGE), 0);
	lv_obj_set_style_text_color(page->temperature, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), 0);
	lv_obj_set_style_text_font(page->state, reins_lvgl_font(REINS_LVGL_FONT_NORMAL), 0);

	lv_label_set_text_static(page->temperature, "--");
	lv_label_set_text_static(page->state, "--");
	reins_lvgl_set_text(past, &monitor_past);
	reins_lvgl_set_text(now, &monitor_now);

	reins_lvgl_set_id(page->temperature, "temperature");
	reins_lvgl_set_id(page->state, "state");
	reins_lvgl_set_id(page->curve, "curve");

	return 0;
}

REINS_APP_DEFINE(monitor, &monitor_title, "main", struct reins_no_state,
		 .order = CONFIG_MONITOR_ORDER, .hidden = IS_ENABLED(CONFIG_MONITOR_HIDDEN));
REINS_PAGE_DEFINE(monitor, main, &monitor_title, struct monitor_page, .open = monitor_open,
		  .update = monitor_update);
REINS_PAGE_WATCH(monitor, main, heater_channel);
