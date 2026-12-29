/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/sys/clock.h>
#include <zephyr/sys/util.h>

#include <bridle/reins/text.h>

#include "monitor_view_model.h"

REINS_TEXT_DEFINE(monitor_off, "Off", "state of the heater");
REINS_TEXT_DEFINE(monitor_heating, "Heating", "state of the heater");
REINS_TEXT_DEFINE(monitor_holding, "Holding", "the oven has the target temperature");
REINS_TEXT_DEFINE(monitor_cooling, "Cooling", "state of the heater");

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
static void extend_curve(struct monitor_view_model *model, const struct heater_status *status)
{
	int32_t second = (int32_t)(status->time / MSEC_PER_SEC);
	int32_t newest = lv_subject_get_int(model->newest);
	int32_t missing = newest < 0 ? 1 : MIN(second - newest, MONITOR_CURVE_POINTS);

	if (missing > 0) {
		int32_t kept = MONITOR_CURVE_POINTS - missing;

		memmove(model->points, &model->points[missing], kept * sizeof(model->points[0]));
		for (int32_t i = kept; i < MONITOR_CURVE_POINTS; i++) {
			model->points[i] = status->temperature;
		}
	}
	/* The last step, because the view draws the points when this changes. */
	lv_subject_set_int(model->newest, second);
}

int monitor_view_model_init(struct monitor_view_model *model)
{
	model->temperature = lv_subject_create(LV_SUBJECT_TYPE_STRING);
	model->state = lv_subject_create(LV_SUBJECT_TYPE_POINTER);
	model->newest = lv_subject_create(LV_SUBJECT_TYPE_INT);
	if (model->temperature == NULL || model->state == NULL || model->newest == NULL) {
		return -ENOMEM;
	}

	lv_subject_set_string_buffer_static(model->temperature, model->temperature_text,
					    model->temperature_before,
					    sizeof(model->temperature_text));
	lv_subject_set_string(model->temperature, "--");
	lv_subject_set_int(model->newest, -1);
	/* No value yet, LVGL leaves these points out. */
	ARRAY_FOR_EACH_PTR(model->points, point) {
		*point = LV_CHART_POINT_NONE;
	}

	return 0;
}

void monitor_view_model_deinit(struct monitor_view_model *model)
{
	lv_subject_delete(model->temperature);
	lv_subject_delete(model->state);
	lv_subject_delete(model->newest);
}

void monitor_view_model_update(struct monitor_view_model *model, const struct heater_status *status)
{
	const struct reins_text *state = states[status->state];

	/* LVGL only tells the view if the text is a different one. */
	lv_subject_snprintf(model->temperature, "%d °C", status->temperature);
	/* LVGL does not compare pointers, it would tell the view each time. */
	if (state != lv_subject_get_pointer(model->state)) {
		lv_subject_set_pointer(model->state, (void *)state);
	}
	extend_curve(model, status);
}
