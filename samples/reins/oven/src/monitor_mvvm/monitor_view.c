/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The Monitor app as model, view and view model (MVVM), see monitor_app.c for what it does.
 * The model is the heater, and the view model has what the page shows. This is the view: it
 * creates the widgets and binds them to the view model. It also registers the app.
 */

#include <errno.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "heater.h"
#include "monitor_view_model.h"

LOG_MODULE_REGISTER(monitor_app, CONFIG_MONITOR_LOG_LEVEL);

/* One line for every 50 °C, including the one at the bottom and the one at the top */
#define CURVE_LINES (HEATER_TARGET_MAX / 50 + 1)

/*
 * More widget memory than the page needs. LVGL does not check all of its allocations, so the
 * page asks before it creates its widgets.
 */
#define WIDGET_MEMORY (sizeof(void *) > 4 ? 5120 : 3584)

REINS_TEXT_DEFINE(monitor_title, "Monitor");
REINS_TEXT_DEFINE(monitor_past, "60 s ago", "at the start of the curve");
REINS_TEXT_DEFINE(monitor_now, "Now", "at the end of the curve");

/* LVGL cannot bind a label to a text of Reins, which follows the language. */
static void state_changed(lv_observer_t *observer, lv_subject_t *subject)
{
	reins_lvgl_set_text(lv_observer_get_target_obj(observer), lv_subject_get_pointer(subject));
}

static void curve_changed(lv_observer_t *observer, lv_subject_t *subject)
{
	ARG_UNUSED(subject);

	lv_chart_refresh(lv_observer_get_target_obj(observer));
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

static int add_curve(struct monitor_view_model *model, lv_obj_t *parent)
{
	lv_obj_t *curve = lv_chart_create(parent);
	lv_chart_series_t *series;
	lv_obj_t *top;

	if (curve == NULL) {
		return -ENOMEM;
	}

	series = lv_chart_add_series(curve, reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY),
				     LV_CHART_AXIS_PRIMARY_Y);
	/* Says how hot the highest line is. */
	top = lv_label_create(curve);
	if (series == NULL || top == NULL) {
		return -ENOMEM;
	}
	lv_label_set_text_fmt(top, "%d °C", HEATER_TARGET_MAX);
	lv_obj_set_style_text_font(top, reins_lvgl_font(REINS_LVGL_FONT_SMALL), 0);
	lv_obj_set_style_text_color(top, reins_lvgl_color(REINS_LVGL_COLOR_TEXT_MUTED), 0);

	lv_chart_set_series_ext_y_array(curve, series, model->points);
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
	reins_lvgl_set_id(curve, "curve");

	return lv_subject_add_observer_obj(model->newest, curve_changed, curve, NULL) != NULL
		       ? 0
		       : -ENOMEM;
}

static int add_widgets(const struct reins_page_context *ctx, struct monitor_view_model *model)
{
	lv_obj_t *content = reins_layout_content(ctx, NULL, 0);
	lv_obj_t *temperature;
	lv_obj_t *state;
	lv_obj_t *past;
	lv_obj_t *now;

	if (content == NULL || add_texts(content, &temperature, &state) != 0 ||
	    add_curve(model, content) != 0 || add_texts(content, &past, &now) != 0) {
		return -ENOMEM;
	}

	lv_obj_set_flex_flow(content, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_style_pad_row(content, reins_lvgl_spacing(REINS_LVGL_SPACING_SMALL), 0);
	lv_obj_set_style_text_font(temperature, reins_lvgl_font(REINS_LVGL_FONT_LARGE), 0);
	lv_obj_set_style_text_color(temperature, reins_lvgl_color(REINS_LVGL_COLOR_TEXT), 0);
	lv_obj_set_style_text_font(state, reins_lvgl_font(REINS_LVGL_FONT_NORMAL), 0);

	lv_label_set_text_static(state, "--");
	reins_lvgl_set_text(past, &monitor_past);
	reins_lvgl_set_text(now, &monitor_now);

	reins_lvgl_set_id(temperature, "temperature");
	reins_lvgl_set_id(state, "state");

	if (lv_label_bind_text(temperature, model->temperature, NULL) == NULL ||
	    lv_subject_add_observer_obj(model->state, state_changed, state, NULL) == NULL) {
		return -ENOMEM;
	}

	return 0;
}

static int monitor_open(struct reins_page_context *ctx)
{
	struct monitor_view_model *model = ctx->state;
	int ret;

	if (!reins_lvgl_has_memory(WIDGET_MEMORY)) {
		return -ENOMEM;
	}

	ret = monitor_view_model_init(model);
	if (ret == 0) {
		ret = add_widgets(ctx, model);
	}
	if (ret != 0) {
		/* Reins does not call close after an error. */
		monitor_view_model_deinit(model);
	}

	return ret;
}

/* Reins deletes the widgets after this. They no longer observe anything then. */
static void monitor_close(struct reins_page_context *ctx)
{
	monitor_view_model_deinit(ctx->state);
}

static int monitor_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
{
	struct heater_status status;
	int ret = zbus_chan_read(channel, &status, K_NO_WAIT);

	if (ret != 0) {
		return ret;
	}
	LOG_DBG("%d °C, state %d", status.temperature, status.state);
	monitor_view_model_update(ctx->state, &status);

	return 0;
}

REINS_APP_DEFINE(monitor, &monitor_title, "main", struct reins_no_state,
		 .order = CONFIG_MONITOR_ORDER, .hidden = IS_ENABLED(CONFIG_MONITOR_HIDDEN));
REINS_PAGE_DEFINE(monitor, main, &monitor_title, struct monitor_view_model, .open = monitor_open,
		  .update = monitor_update, .close = monitor_close);
REINS_PAGE_WATCH(monitor, main, heater_channel);
