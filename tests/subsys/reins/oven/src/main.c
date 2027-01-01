/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/device.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/zbus/zbus.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/reins.h>

#include "heater.h"
#include "widget_memory.h"

/**
 * @defgroup bridle_reins_oven_tests Reins Oven Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Longer than LVGL needs to read the touch panel and to draw */
#define SETTLE K_MSEC(600)

/* The curve has a point for each second of the last minute, and one for now. */
#define POINTS 61

#define PAGE_CHANGES    100
#define WARM_UP_CHANGES 12

static const struct device *const touch = DEVICE_DT_GET(DT_CHOSEN(zephyr_touch));

/* The first temperature that the heater has published in each second */
static int temperatures[1024];

static void record(const struct zbus_channel *channel)
{
	const struct heater_status *status = zbus_chan_const_msg(channel);
	int64_t second = status->time / MSEC_PER_SEC;

	if (second < ARRAY_SIZE(temperatures) && temperatures[second] == 0) {
		temperatures[second] = status->temperature;
	}
}

ZBUS_LISTENER_DEFINE(recorder, record);
ZBUS_CHAN_ADD_OBS(heater_channel, recorder, 0);

/*
 * Helpers
 */

/* Wait for the input thread and for the page change. */
static void sync(void)
{
	k_sleep(K_MSEC(10));
	k_work_queue_drain(lvgl_get_workqueue(), false);
}

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	sync();
}

static void key(uint16_t code)
{
	zassert_ok(input_report_key(NULL, code, 1, true, K_FOREVER));
	zassert_ok(input_report_key(NULL, code, 0, true, K_FOREVER));
	sync();
}

/* The caller has to hold the lock of LVGL. */
static lv_obj_t *find(const char *id)
{
	return lv_obj_find_by_name(lv_screen_active(), id);
}

static bool is_visible(const char *id)
{
	bool visible;

	lvgl_lock();
	visible = find(id) != NULL;
	lvgl_unlock();

	return visible;
}

static void tap(const char *id)
{
	lv_area_t area;
	lv_obj_t *obj;

	lvgl_lock();
	obj = find(id);
	if (obj != NULL) {
		lv_obj_get_coords(obj, &area);
	}
	lvgl_unlock();
	zassert_not_null(obj, "%s is not visible", id);

	input_report_abs(touch, INPUT_ABS_X, (area.x1 + area.x2) / 2, false, K_FOREVER);
	input_report_abs(touch, INPUT_ABS_Y, (area.y1 + area.y2) / 2, false, K_FOREVER);
	input_report_key(touch, INPUT_BTN_TOUCH, 1, true, K_FOREVER);
	k_sleep(K_MSEC(150));
	input_report_key(touch, INPUT_BTN_TOUCH, 0, true, K_FOREVER);
	k_sleep(K_MSEC(150));
}

/* Copy the curve, from the oldest point to the newest one. */
static void read_curve(int32_t curve[POINTS])
{
	const lv_obj_t *chart;

	lvgl_lock();
	chart = find("curve");
	if (chart != NULL && lv_chart_get_point_count(chart) == POINTS) {
		lv_chart_series_t *series = lv_chart_get_series_next(chart, NULL);
		const int32_t *points = lv_chart_get_series_y_array(chart, series);
		uint32_t oldest = lv_chart_get_x_start_point(chart, series);

		for (size_t i = 0; i < POINTS; i++) {
			curve[i] = points[(oldest + i) % POINTS];
		}
	} else {
		chart = NULL;
	}
	lvgl_unlock();
	zassert_not_null(chart, "There is no curve");
}

/* Sleep until the middle of a second, so that the heater does not publish a new one now. */
static int64_t middle_of_second(void)
{
	k_sleep(K_MSEC(MSEC_PER_SEC + MSEC_PER_SEC / 2 - k_uptime_get() % MSEC_PER_SEC));

	return k_uptime_get() / MSEC_PER_SEC;
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	heater_set_target(180);
	zassert_ok(reins_home());
	k_sleep(SETTLE);
}

/**
 * @brief The curve shows the last minute, also after it has been open for longer than that
 *
 * The heater changes its target in between, so that a curve that is shifted by a second is
 * different from the right one.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_curve)
{
	int32_t curve[POINTS];
	int64_t now;

	open_page("monitor");
	k_sleep(K_SECONDS(40));
	heater_set_target(80);
	k_sleep(K_SECONDS(20));
	heater_set_target(230);
	k_sleep(K_SECONDS(30));

	now = middle_of_second();
	read_curve(curve);
	for (int i = 0; i < POINTS; i++) {
		int expected = temperatures[now - (POINTS - 1) + i];

		zassert_equal(curve[i], expected, "%d s ago: %d instead of %d", POINTS - 1 - i,
			      curve[i], expected);
	}
}

/**
 * @brief The curve starts empty each time the page opens
 *
 * The page does not know what was before, so it must not draw a line there.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_curve_starts_empty)
{
	int32_t curve[POINTS];

	open_page("monitor");
	k_sleep(K_SECONDS(10));
	zassert_ok(reins_home());
	(void)middle_of_second();
	open_page("monitor");
	read_curve(curve);
	for (int i = 0; i < POINTS - 1; i++) {
		zassert_equal(curve[i], LV_CHART_POINT_NONE, "Point %d is %d", i, curve[i]);
	}
	zassert_not_equal(curve[POINTS - 1], LV_CHART_POINT_NONE);
}

static void block_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	k_sleep(K_SECONDS(5));
}

/**
 * @brief The curve does not get shorter if the UI thread was busy for some seconds
 *
 * Then the page gets a single update for many values. The missing points are part of the time
 * that has passed.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_curve_after_a_pause)
{
	static K_WORK_DEFINE(block_work, block_handler);
	int32_t curve[POINTS];
	int64_t start;
	int64_t now;
	int count = 0;

	(void)middle_of_second();
	open_page("monitor");
	start = k_uptime_get() / MSEC_PER_SEC;
	k_sleep(K_SECONDS(3));
	k_work_submit_to_queue(lvgl_get_workqueue(), &block_work);
	k_sleep(K_SECONDS(8));

	now = middle_of_second();
	read_curve(curve);
	for (int i = 0; i < POINTS; i++) {
		count += curve[i] != LV_CHART_POINT_NONE;
	}
	zassert_equal(count, now - start + 1, "%d points in %d seconds", count, (int)(now - start));
}

/* Makes the page update much more often than the heater does. */
static void hurry_handler(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	(void)zbus_chan_notify(&heater_channel, K_NO_WAIT);
}

static void change_pages(int count)
{
	static const char *const pages[] = {"monitor", "oven/main", "oven/timer"};

	for (int i = 0; i < count; i++) {
		if (i % 4 == 3) {
			zassert_ok(reins_home());
		} else {
			zassert_ok(reins_open(pages[i % 4], NULL, 0));
		}
		/* Not a multiple of the 10 ms of the timer, so they meet at different moments. */
		k_sleep(K_MSEC(37));
	}
}

/**
 * @brief Pages change 100 times while values arrive, and all widget memory comes back
 *
 * The values arrive 100 times per second. LVGL draws in between, and with the address
 * sanitizer, it is an error to touch the state of a page that is closed.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_page_changes)
{
	static K_TIMER_DEFINE(hurry, hurry_handler, NULL);
	size_t start;

	k_timer_start(&hurry, K_MSEC(10), K_MSEC(10));
	/* LVGL keeps some spare memory, after a few changes this stays the same. */
	change_pages(WARM_UP_CHANGES);
	k_sleep(SETTLE);
	start = widget_memory_used();

	change_pages(PAGE_CHANGES);
	k_sleep(SETTLE);
	k_timer_stop(&hurry);
	zassert_equal(widget_memory_used(), start, "%zu bytes instead of %zu", widget_memory_used(),
		      start);
}

/**
 * @brief The user opens Monitor from the launcher and returns, only with keys
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_keys_only)
{
	int32_t curve[POINTS];

	/* The first row is the oven. The first key only shows the focus. */
	for (int i = 0; i < 3; i++) {
		lv_obj_t *row;
		bool focused;

		lvgl_lock();
		row = find("monitor");
		focused = row != NULL && lv_obj_has_state(row, LV_STATE_FOCUS_KEY);
		lvgl_unlock();
		if (focused) {
			break;
		}
		key(INPUT_KEY_DOWN);
	}
	key(INPUT_KEY_ENTER);
	read_curve(curve);

	key(INPUT_KEY_ESC);
	zassert_false(is_visible("curve"));
	zassert_true(is_visible("monitor"));
}

/**
 * @brief The user opens Monitor from the launcher and returns, only with touch
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_touch_only)
{
	int32_t curve[POINTS];

	tap("monitor");
	read_curve(curve);

	tap("status-home");
	zassert_false(is_visible("curve"));
	zassert_true(is_visible("monitor"));
}

/* Does the label with this id show the text? */
static bool shows(const char *id, const char *text)
{
	lv_obj_t *label;
	bool same;

	lvgl_lock();
	label = find(id);
	same = label != NULL && strcmp(lv_label_get_text(label), text) == 0;
	lvgl_unlock();

	return same;
}

static void set_text(const char *id, const char *text)
{
	lv_obj_t *label;

	lvgl_lock();
	label = find(id);
	if (label != NULL) {
		lv_label_set_text_static(label, text);
	}
	lvgl_unlock();
	zassert_not_null(label, "%s is not visible", id);
}

/**
 * @brief The labels only change if there is a new value
 *
 * The heater publishes five times per second, also if nothing has changed. The test writes
 * another text into the labels, so it notices if a page sets them again.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_labels_only_change_with_value)
{
	static const struct {
		const char *page;
		const char *label;
		const char *hold;
		const char *cool;
	} cases[] = {
		{"oven/main", "temperature", "180 °C", NULL},
		{"oven/main", "target", "Target 180 °C", "Target 100 °C"},
		{"monitor", "temperature", "180 °C", NULL},
		{"monitor", "state", "Holding", "Cooling"},
	};

	ARRAY_FOR_EACH_PTR(cases, c) {
		heater_set_target(180);
		/* Until the oven has the target temperature */
		k_sleep(K_SECONDS(60));
		open_page(c->page);
		zassert_true(shows(c->label, c->hold), "%s on %s", c->label, c->page);

		set_text(c->label, "?");
		k_sleep(K_SECONDS(2));
		zassert_true(shows(c->label, "?"), "%s on %s was set again", c->label, c->page);

		heater_set_target(100);
		k_sleep(K_SECONDS(2));
		zassert_false(shows(c->label, "?"), "%s on %s is too old", c->label, c->page);
		zassert_true(c->cool == NULL || shows(c->label, c->cool), "%s on %s", c->label,
			     c->page);
		zassert_ok(reins_home());
		sync();
	}
}

/**
 * @brief The mark in the bar is at the target temperature
 *
 * When the oven has reached the target, the bar has to end at the mark.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_target_mark)
{
	static const int targets[] = {HEATER_TARGET_MIN, 120, HEATER_TARGET_MAX};

	open_page("oven/main");
	ARRAY_FOR_EACH_PTR(targets, target) {
		lv_area_t bar;
		lv_area_t mark;
		int expected;

		heater_set_target(*target);
		k_sleep(SETTLE);
		lvgl_lock();
		lv_obj_get_coords(find("temperature-bar"), &bar);
		lv_obj_get_coords(find("target-mark"), &mark);
		lvgl_unlock();

		expected = bar.x1 + lv_area_get_width(&bar) * *target / HEATER_TARGET_MAX - 1;
		zassert_within(mark.x2, expected, 1, "Mark for %d ends at %d instead of %d",
			       *target, mark.x2, expected);
	}
}

/**
 * @brief Back leads from the timer page to the main page, however the timer page was opened
 *
 * The app has no code for this, Reins opens the default page of an app first.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_back_from_timer)
{
	open_page("oven/timer");
	key(INPUT_KEY_ESC);
	zassert_true(is_visible("open-timer"), "Not on the main page");

	key(INPUT_KEY_ESC);
	zassert_true(is_visible("monitor"), "Not in the launcher");

	open_page("oven/main");
	open_page("oven/timer");
	key(INPUT_KEY_ESC);
	zassert_true(is_visible("open-timer"), "Not on the main page");
	key(INPUT_KEY_ESC);
	zassert_true(is_visible("monitor"), "Not in the launcher");
}

ZTEST_SUITE(reins_oven, NULL, NULL, before, NULL, NULL);
