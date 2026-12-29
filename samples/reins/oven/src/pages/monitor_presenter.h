/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The presenter of Monitor decides what the view shows. It does not know LVGL, so a test can
 * put another view in its place.
 */

#ifndef MONITOR_PRESENTER_H_
#define MONITOR_PRESENTER_H_

#include <stdint.h>

#include <bridle/reins/text.h>

#include "service/heater.h"

/** The curve has one point per second, from 60 seconds ago until now. */
#define MONITOR_CURVE_POINTS 61

/** What the presenter needs from a view. The view, or a test, defines these. */
struct monitor_view;

/** @brief Show the temperature, the view copies the text */
void monitor_view_show_temperature(struct monitor_view *view, const char *text);

/** @brief Show what the heater does, in the current language */
void monitor_view_show_state(struct monitor_view *view, const struct reins_text *text);

/** @brief Add this number of points with the same temperature to the end of the curve */
void monitor_view_extend_curve(struct monitor_view *view, int temperature, int points);

/** @brief State of the presenter, a part of the page state */
struct monitor_presenter {
	struct monitor_view *view;
	/** Time of the newest point in seconds since startup, or -1 if there is none */
	int64_t newest;
	/** What the view shows, after the first update */
	int temperature;
	enum heater_state state;
};

/** @brief Start with a view that shows no value yet */
void monitor_presenter_init(struct monitor_presenter *presenter, struct monitor_view *view);

/** @brief Show a new status of the heater */
void monitor_presenter_update(struct monitor_presenter *presenter,
			      const struct heater_status *status);

#endif /* MONITOR_PRESENTER_H_ */
