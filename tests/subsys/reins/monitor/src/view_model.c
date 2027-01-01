/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The view model of Monitor with observers that only count. There is no display. */

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <lvgl.h>

#include <bridle/reins/text.h>

#include "monitor_view_model.h"

/* The group of these tests is in presenter.c. */

static struct monitor_view_model model;
/* How often the subjects have told that they have changed */
static int temperature_changes;
static int state_changes;
static int curve_changes;

static void count(lv_observer_t *observer, lv_subject_t *subject)
{
	int *changes = lv_observer_get_user_data(observer);

	ARG_UNUSED(subject);
	(*changes)++;
}

static void update(int64_t time, int temperature, enum heater_state state)
{
	const struct heater_status status = {
		.time = time,
		.temperature = temperature,
		.state = state,
	};

	monitor_view_model_update(&model, &status);
}

static int points(void)
{
	int number = 0;

	ARRAY_FOR_EACH_PTR(model.points, point) {
		number += *point != LV_CHART_POINT_NONE;
	}

	return number;
}

static void *setup(void)
{
	/* Subjects and observers need the memory of LVGL. */
	lv_init();

	return NULL;
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	zassert_ok(monitor_view_model_init(&model));
	zassert_not_null(lv_subject_add_observer(model.temperature, count, &temperature_changes));
	zassert_not_null(lv_subject_add_observer(model.state, count, &state_changes));
	zassert_not_null(lv_subject_add_observer(model.newest, count, &curve_changes));
	/* LVGL calls an observer once when it is added. */
	temperature_changes = 0;
	state_changes = 0;
	curve_changes = 0;
}

static void after(void *fixture)
{
	ARG_UNUSED(fixture);

	monitor_view_model_deinit(&model);
}

/**
 * @brief The subjects have the temperature with its unit, and a text for each state
 *
 * @ingroup bridle_reins_monitor_tests
 */
ZTEST(reins_monitor_view_model, test_texts)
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

	zassert_str_equal(lv_subject_get_string(model.temperature), "--");
	zassert_is_null(lv_subject_get_pointer(model.state));

	ARRAY_FOR_EACH_PTR(cases, c) {
		const struct reins_text *text;

		update(0, 180, c->state);
		text = lv_subject_get_pointer(model.state);
		zassert_str_equal(lv_subject_get_string(model.temperature), "180 °C");
		zassert_str_equal(text->english, c->text);
	}
}

/**
 * @brief The view only hears of a value that has changed, but always of the first one
 *
 * The first values are 0 and HEATER_OFF, the same as in an empty view model.
 *
 * @ingroup bridle_reins_monitor_tests
 */
ZTEST(reins_monitor_view_model, test_only_changes)
{
	update(0, 0, HEATER_OFF);
	zassert_equal(temperature_changes, 1);
	zassert_equal(state_changes, 1);

	update(200, 0, HEATER_OFF);
	zassert_equal(temperature_changes, 1);
	zassert_equal(state_changes, 1);

	update(400, 2, HEATER_OFF);
	zassert_equal(temperature_changes, 2);
	zassert_equal(state_changes, 1);

	update(600, 2, HEATER_HEATING);
	zassert_equal(temperature_changes, 2);
	zassert_equal(state_changes, 2);
}

/**
 * @brief The curve gets one point per second, however often the heater publishes
 *
 * @ingroup bridle_reins_monitor_tests
 */
ZTEST(reins_monitor_view_model, test_point_per_second)
{
	const int32_t *newest = &model.points[MONITOR_CURVE_POINTS - 1];

	/* The first point does not depend on the time since startup. */
	update(100900, 20, HEATER_HEATING);
	zassert_equal(points(), 1);
	zassert_equal(*newest, 20);
	zassert_equal(curve_changes, 1);

	update(101100, 22, HEATER_HEATING);
	zassert_equal(points(), 2);
	zassert_equal(newest[-1], 20);
	zassert_equal(*newest, 22);
	zassert_equal(curve_changes, 2);

	update(101300, 24, HEATER_HEATING);
	update(101900, 26, HEATER_HEATING);
	zassert_equal(points(), 2);
	zassert_equal(*newest, 22);
	zassert_equal(curve_changes, 2);
}

/**
 * @brief After a pause, the curve gets the missing points, but never more than it has
 *
 * @ingroup bridle_reins_monitor_tests
 */
ZTEST(reins_monitor_view_model, test_pause)
{
	update(1000, 20, HEATER_HEATING);
	update(6000, 30, HEATER_HEATING);
	zassert_equal(points(), 1 + 5);
	zassert_equal(model.points[MONITOR_CURVE_POINTS - 6], 20);
	zassert_equal(model.points[MONITOR_CURVE_POINTS - 5], 30);

	update(1000000, 40, HEATER_HEATING);
	ARRAY_FOR_EACH(model.points, i) {
		zassert_equal(model.points[i], 40, "Point %zu is %d", i, model.points[i]);
	}
}

ZTEST_SUITE(reins_monitor_view_model, NULL, setup, before, after, NULL);
