/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The presenter of Monitor with a view that only records what the presenter says */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include "pages/monitor_presenter.h"

/**
 * @defgroup bridle_reins_oven_logic_tests Reins Monitor Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

struct monitor_view {
	char temperature[16];
	const struct reins_text *state;
	int curve_temperature;
	int curve_points;
	/* How often the presenter has called one of the functions */
	int temperature_calls;
	int state_calls;
};

static struct monitor_view view;
static struct monitor_presenter presenter;

void monitor_view_show_temperature(struct monitor_view *v, const char *text)
{
	strncpy(v->temperature, text, sizeof(v->temperature) - 1);
	v->temperature_calls++;
}

void monitor_view_show_state(struct monitor_view *v, const struct reins_text *text)
{
	v->state = text;
	v->state_calls++;
}

void monitor_view_extend_curve(struct monitor_view *v, int temperature, int points)
{
	v->curve_temperature = temperature;
	v->curve_points += points;
}

static void update(int64_t time, int temperature, enum heater_state state)
{
	const struct heater_status status = {
		.time = time,
		.temperature = temperature,
		.state = state,
	};

	monitor_presenter_update(&presenter, &status);
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	view = (struct monitor_view){0};
	monitor_presenter_init(&presenter, &view);
}

/**
 * @brief The view shows the temperature with its unit, and a text for each state
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_monitor_presenter, test_texts)
{
	static const struct {
		enum heater_state state;
		const char *text;
	} cases[] = {
		{HEATER_OFF, "Off"},
		{HEATER_HEATING, "Heating"},
		{HEATER_HOLDING, "Holding"},
		{HEATER_COOLING, "Cooling"},
	};

	ARRAY_FOR_EACH_PTR(cases, c) {
		update(0, 180, c->state);
		zassert_str_equal(view.temperature, "180 °C");
		zassert_str_equal(view.state->english, c->text);
	}
}

/**
 * @brief The view only gets a value that has changed, but always the first one
 *
 * The first values are 0 and HEATER_OFF, the same as in an empty presenter.
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_monitor_presenter, test_only_changes)
{
	update(0, 0, HEATER_OFF);
	zassert_equal(view.temperature_calls, 1);
	zassert_equal(view.state_calls, 1);

	update(200, 0, HEATER_OFF);
	zassert_equal(view.temperature_calls, 1);
	zassert_equal(view.state_calls, 1);

	update(400, 2, HEATER_OFF);
	zassert_equal(view.temperature_calls, 2);
	zassert_equal(view.state_calls, 1);

	update(600, 2, HEATER_HEATING);
	zassert_equal(view.temperature_calls, 2);
	zassert_equal(view.state_calls, 2);
}

/**
 * @brief The curve gets one point per second, however often the heater publishes
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_monitor_presenter, test_point_per_second)
{
	/* The first point does not depend on the time since startup. */
	update(100900, 20, HEATER_HEATING);
	zassert_equal(view.curve_points, 1);

	update(101100, 22, HEATER_HEATING);
	zassert_equal(view.curve_points, 2);
	zassert_equal(view.curve_temperature, 22);

	update(101300, 24, HEATER_HEATING);
	update(101900, 26, HEATER_HEATING);
	zassert_equal(view.curve_points, 2);
	zassert_equal(view.curve_temperature, 22);
}

/**
 * @brief After a pause, the curve gets the missing points, but never more than it has
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_monitor_presenter, test_pause)
{
	update(1000, 20, HEATER_HEATING);
	update(6000, 30, HEATER_HEATING);
	zassert_equal(view.curve_points, 1 + 5);
	zassert_equal(view.curve_temperature, 30);

	view.curve_points = 0;
	update(1000000, 40, HEATER_HEATING);
	zassert_equal(view.curve_points, MONITOR_CURVE_POINTS);
}

ZTEST_SUITE(reins_monitor_presenter, NULL, NULL, before, NULL, NULL);
