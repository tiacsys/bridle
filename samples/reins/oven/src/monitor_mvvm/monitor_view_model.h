/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The view model of Monitor has everything that the view shows, as subjects of LVGL. It does
 * not know the view. The widgets observe the subjects, and LVGL tells them about each change.
 */

#ifndef MONITOR_VIEW_MODEL_H_
#define MONITOR_VIEW_MODEL_H_

#include <stdint.h>

#include <lvgl.h>

#include "heater.h"

/** The curve has one point per second, from 60 seconds ago until now. */
#define MONITOR_CURVE_POINTS 61

/** @brief State of the view model, a part of the page state */
struct monitor_view_model {
	/** String: the temperature, or "--" before the first update */
	lv_subject_t *temperature;
	/** Pointer to a reins_text: what the heater does, or NULL before the first update */
	lv_subject_t *state;
	/**
	 * Integer: time of the newest point in seconds since startup, or -1 if there is none.
	 * A subject cannot hold the curve itself, so this one tells that the points are new.
	 */
	lv_subject_t *newest;
	/** The curve, the oldest point comes first */
	int32_t points[MONITOR_CURVE_POINTS];

	/** Memory for the subject of the temperature, which compares the new with the old text */
	char temperature_text[16];
	char temperature_before[16];
};

/**
 * @brief Start without any value
 *
 * The subjects need widget memory. Call monitor_view_model_deinit() also after an error.
 *
 * @retval 0       On success
 * @retval -ENOMEM There is not enough widget memory
 */
int monitor_view_model_init(struct monitor_view_model *model);

/**
 * @brief Delete the subjects
 *
 * The widgets no longer observe them after that, and can be deleted later.
 */
void monitor_view_model_deinit(struct monitor_view_model *model);

/** @brief Take over a new status of the heater, on the UI thread */
void monitor_view_model_update(struct monitor_view_model *model,
			       const struct heater_status *status);

#endif /* MONITOR_VIEW_MODEL_H_ */
