/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/sys/clock.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/util.h>

#include "monitor_presenter.h"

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
static void extend_curve(struct monitor_presenter *presenter, const struct heater_status *status)
{
	int64_t second = status->time / MSEC_PER_SEC;
	int64_t missing =
		presenter->newest < 0 ? 1 : MIN(second - presenter->newest, MONITOR_CURVE_POINTS);

	if (missing > 0) {
		monitor_view_extend_curve(presenter->view, status->temperature, (int)missing);
	}
	presenter->newest = second;
}

void monitor_presenter_init(struct monitor_presenter *presenter, struct monitor_view *view)
{
	*presenter = (struct monitor_presenter){.view = view, .newest = -1};
}

void monitor_presenter_update(struct monitor_presenter *presenter,
			      const struct heater_status *status)
{
	bool first = presenter->newest < 0;

	/* LVGL also draws a label again if its text is the same. */
	if (first || status->temperature != presenter->temperature) {
		char text[16];

		presenter->temperature = status->temperature;
		snprintk(text, sizeof(text), "%d °C", status->temperature);
		monitor_view_show_temperature(presenter->view, text);
	}
	if (first || status->state != presenter->state) {
		presenter->state = status->state;
		monitor_view_show_state(presenter->view, states[status->state]);
	}
	extend_curve(presenter, status);
}
