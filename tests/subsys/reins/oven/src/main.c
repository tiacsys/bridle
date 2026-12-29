/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdlib.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/sys/iterable_sections.h>
#include <zephyr/zbus/zbus.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>
/* For lv_text_encoded_next(). LVGL can change this header at any time. */
#include <lvgl_private.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/language.h>
#include <bridle/reins/reins.h>

#include "oven_app.h"
#include "service/baking.h"
#include "service/heater.h"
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

/* More widget memory than Monitor needs, also on a 64-bit PC */
#define LARGE_PIECE 8192
/* Enough widget memory for the launcher, but not for Monitor */
#define SMALL_PIECE 1536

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

/* Touch the element for this long. */
static void hold(const char *id, int ms)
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
	k_sleep(K_MSEC(ms));
	input_report_key(touch, INPUT_BTN_TOUCH, 0, true, K_FOREVER);
	k_sleep(K_MSEC(150));
}

static void tap(const char *id)
{
	hold(id, 150);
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
	struct oven *oven = reins_page_find("oven")->app->state;

	ARG_UNUSED(fixture);

	baking_stop();
	lvgl_lock();
	oven_set_minutes(oven, 30);
	lvgl_unlock();
	zassert_ok(reins_language_set("en"));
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

/* Count the pixels of the display that have the color of the curve. */
static int count_curve_pixels(void)
{
	static uint16_t pixels[DT_PROP(DT_CHOSEN(zephyr_display), width)];
	const struct device *display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	const struct display_buffer_descriptor desc = {
		.buf_size = sizeof(pixels),
		.width = ARRAY_SIZE(pixels),
		.height = 1,
		.pitch = ARRAY_SIZE(pixels),
	};
	uint16_t color = lv_color_to_u16(reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY));
	int count = 0;
	int ret = 0;

	lvgl_lock();
	for (uint16_t y = 0; y < DT_PROP(DT_CHOSEN(zephyr_display), height) && ret == 0; y++) {
		ret = display_read(display, 0, y, &desc, pixels);
		ARRAY_FOR_EACH_PTR(pixels, pixel) {
			count += *pixel == color;
		}
	}
	lvgl_unlock();
	zassert_ok(ret);

	return count;
}

/**
 * @brief The curve on the display grows while the page is open
 *
 * The other tests only read the points. If nobody told LVGL about a new point, they would
 * succeed, but the user would see an old curve.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_curve_is_drawn)
{
	int before_growth;
	int after_growth;

	/* The temperature stays the same, so the labels do not change any more. */
	k_sleep(K_SECONDS(60));
	open_page("monitor");
	k_sleep(K_SECONDS(5));
	before_growth = count_curve_pixels();
	k_sleep(K_SECONDS(20));
	after_growth = count_curve_pixels();

	zassert_true(before_growth > 0, "There is no curve");
	zassert_true(after_growth > 3 * before_growth, "%d pixels, before %d", after_growth,
		     before_growth);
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
 * @brief With little widget memory, Monitor opens completely or not at all
 *
 * The launcher closes first if there is not enough memory for both. If the memory is still not
 * enough, the user is back in the launcher, and Monitor has left nothing behind.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_little_memory)
{
	size_t start = 0;
	int opened = 0;

	for (size_t size = SMALL_PIECE; size <= LARGE_PIECE; size += 128) {
		bool complete;
		bool launcher;

		lvgl_lock();
		widget_memory_leave(size);
		lvgl_unlock();
		zassert_ok(reins_open("monitor", NULL, 0));
		sync();
		lvgl_lock();
		widget_memory_release();
		complete = find("temperature") != NULL && find("state") != NULL &&
			   find("curve") != NULL;
		launcher = find("monitor") != NULL;
		lvgl_unlock();

		zassert_true(complete != launcher, "%zu bytes: neither of the pages", size);
		opened += complete;
		/* The heater publishes, so a widget that is gone gets a value now. */
		k_sleep(SETTLE);
		zassert_ok(reins_home());
		k_sleep(SETTLE);
		if (size == SMALL_PIECE) {
			start = widget_memory_used();
		}
		zassert_equal(widget_memory_used(), start, "%zu bytes instead of %zu, with %zu",
			      widget_memory_used(), start, size);
	}

	zassert_true(opened > 0, "Monitor needs more than %d bytes", LARGE_PIECE);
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

/*
 * German
 */

static void set_language(const char *code)
{
	zassert_ok(reins_language_set(code));
	sync();
}

/* The label, or the label in the button or row with this id. Hold the lock of LVGL. */
static const char *text_of(const char *id)
{
	lv_obj_t *obj = find(id);

	/* A dialog is on the top layer. */
	if (obj == NULL) {
		obj = lv_obj_find_by_name(lv_layer_top(), id);
	}
	if (obj != NULL && !lv_obj_check_type(obj, &lv_label_class)) {
		obj = lv_obj_get_child(obj, 0);
	}

	return obj != NULL && lv_obj_check_type(obj, &lv_label_class) ? lv_label_get_text(obj) : "";
}

static void expect(const char *id, const char *expected)
{
	char found[96];

	lvgl_lock();
	snprintk(found, sizeof(found), "%s", text_of(id));
	lvgl_unlock();
	zassert_str_equal(found, expected, "%s shows \"%s\", not \"%s\"", id, found, expected);
}

/* The widget with the frame of the focus, or NULL. Hold the lock of LVGL. */
static lv_obj_t *focused_below(lv_obj_t *obj)
{
	if (lv_obj_has_state(obj, LV_STATE_FOCUS_KEY) && !lv_obj_is_hidden(obj)) {
		return obj;
	}
	for (uint32_t i = 0; i < lv_obj_get_child_count(obj); i++) {
		lv_obj_t *found = focused_below(lv_obj_get_child(obj, i));

		if (found != NULL) {
			return found;
		}
	}

	return NULL;
}

static bool has_focus(const char *id)
{
	lv_obj_t *obj;
	bool focused;

	lvgl_lock();
	obj = find(id);
	if (obj == NULL) {
		obj = lv_obj_find_by_name(lv_layer_top(), id);
	}
	focused = obj != NULL && lv_obj_has_state(obj, LV_STATE_FOCUS_KEY);
	lvgl_unlock();

	return focused;
}

static void move_focus_to(const char *id)
{
	for (int i = 0; i < 12 && !has_focus(id); i++) {
		key(INPUT_KEY_TAB);
	}
	zassert_true(has_focus(id), "%s does not get the focus", id);
}

/**
 * @brief All texts of the image have a translation into each language
 *
 * The image has Reins, the launcher, the gallery, the oven and Monitor. A text that is the
 * same in two languages has a translation as well, so that nobody has forgotten it.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_all_texts_translated)
{
	int missing = 0;

	for (const struct reins_language *language = reins_language_next(NULL); language != NULL;
	     language = reins_language_next(language)) {
		if (strcmp(language->code, "en") == 0) {
			continue;
		}
		STRUCT_SECTION_FOREACH(reins_text, text) {
			if (reins_translation_find(language, text) == NULL) {
				TC_PRINT("No translation into %s: %s \"%s\"\n", language->code,
					 text->id, text->english);
				missing++;
			}
		}
		STRUCT_SECTION_FOREACH(reins_text_plural, text) {
			if (reins_translation_plural_find(language, text) == NULL) {
				TC_PRINT("No translation into %s: %s \"%s\"\n", language->code,
					 text->id, text->other);
				missing++;
			}
		}
	}

	zassert_equal(missing, 0, "%d texts have no translation", missing);
}

/**
 * @brief Each translation of a text with a number has all forms that its language uses
 *
 * The rule of the language selects the forms for the numbers from 0 to 200. This is enough for
 * the whole numbers that a small device shows. A form that is missing is the form "other", so the
 * user sees a wrong form, and nothing else tells about it.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_all_forms_translated)
{
	int missing = 0;

	STRUCT_SECTION_FOREACH(reins_translation_plural, translation) {
		const struct reins_plural_forms *forms = &translation->forms;
		const struct {
			const char *name;
			const char *string;
		} all[] = {
			[REINS_PLURAL_ZERO] = {"zero", forms->zero},
			[REINS_PLURAL_ONE] = {"one", forms->one},
			[REINS_PLURAL_TWO] = {"two", forms->two},
			[REINS_PLURAL_FEW] = {"few", forms->few},
			[REINS_PLURAL_MANY] = {"many", forms->many},
			[REINS_PLURAL_OTHER] = {"other", forms->other},
		};
		const char *code = translation->language->code;
		reins_plural_rule_t rule = translation->language->plural;
		uint32_t seen = 0;

		for (unsigned int number = 0; number <= 200; number++) {
			enum reins_plural_form form =
				number == 1 ? REINS_PLURAL_ONE : REINS_PLURAL_OTHER;

			if (rule != NULL) {
				form = rule(number);
			}
			zassert_true((unsigned int)form < ARRAY_SIZE(all),
				     "The rule of %s gives %d for %u", code, form, number);
			if (all[form].string == NULL && (seen & BIT(form)) == 0) {
				TC_PRINT("%s in %s has no form \"%s\", for example for %u\n",
					 translation->text->id, code, all[form].name, number);
				missing++;
			}
			seen |= BIT(form);
		}
	}

	zassert_equal(missing, 0, "%d forms are missing", missing);
}

/* Count the characters of a string that a font of the theme does not have. */
static int missing_glyphs(const char *id, const char *string)
{
	int missing = 0;

	for (int i = 0; i < REINS_LVGL_FONT_COUNT; i++) {
		const lv_font_t *font = reins_lvgl_font(i);
		uint32_t at = 0;
		uint32_t character;

		while ((character = lv_text_encoded_next(string, &at)) != 0) {
			lv_font_glyph_dsc_t glyph;

			if (character != '\n' &&
			    !lv_font_get_glyph_dsc(font, &glyph, character, 0)) {
				TC_PRINT("Font %d has no U+%04X, which %s needs\n", i, character,
					 id);
				missing++;
			}
		}
	}

	return missing;
}

/**
 * @brief The fonts of the theme have all characters of all texts, in all languages
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_fonts_have_all_characters)
{
	int missing = 0;

	lvgl_lock();
	STRUCT_SECTION_FOREACH(reins_text, text) {
		missing += missing_glyphs(text->id, text->english);
	}
	STRUCT_SECTION_FOREACH(reins_translation, translation) {
		missing += missing_glyphs(translation->text->id, translation->string);
	}
	STRUCT_SECTION_FOREACH(reins_text_plural, text) {
		missing += missing_glyphs(text->id, text->one);
		missing += missing_glyphs(text->id, text->other);
	}
	STRUCT_SECTION_FOREACH(reins_translation_plural, translation) {
		const struct reins_plural_forms *forms = &translation->forms;
		const char *const strings[] = {
			forms->zero, forms->one, forms->two, forms->few, forms->many, forms->other,
		};

		ARRAY_FOR_EACH(strings, i) {
			if (strings[i] != NULL) {
				missing += missing_glyphs(translation->text->id, strings[i]);
			}
		}
	}
	STRUCT_SECTION_FOREACH(reins_language, language) {
		missing += missing_glyphs(language->code, language->name);
	}
	/* Also what a language can need that the texts do not have yet */
	missing += missing_glyphs("German", "ÄÖÜäöüß€„“–°•");
	lvgl_unlock();

	zassert_equal(missing, 0, "%d characters are missing", missing);
}

/**
 * @brief The German fonts have all that the fonts of LVGL have, with the same size
 *
 * So the pages look the same with both, and the symbols of LVGL work.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_fonts_like_lvgl)
{
	static const struct {
		const lv_font_t *lvgl;
		const lv_font_t *german;
	} fonts[] = {
		{&lv_font_montserrat_14, &reins_lvgl_montserrat_14},
		{&lv_font_montserrat_18, &reins_lvgl_montserrat_18},
		{&lv_font_montserrat_28, &reins_lvgl_montserrat_28},
	};
	int different = 0;
	int count = 0;

	lvgl_lock();
	ARRAY_FOR_EACH_PTR(fonts, pair) {
		different += pair->german->line_height != pair->lvgl->line_height;
		different += pair->german->base_line != pair->lvgl->base_line;
		for (uint32_t character = 0x20; character <= 0xffff; character++) {
			lv_font_glyph_dsc_t a;
			lv_font_glyph_dsc_t b;

			if (!lv_font_get_glyph_dsc(pair->lvgl, &a, character, 0)) {
				continue;
			}
			count++;
			if (!lv_font_get_glyph_dsc(pair->german, &b, character, 0) ||
			    a.adv_w != b.adv_w || a.box_w != b.box_w || a.box_h != b.box_h ||
			    a.ofs_x != b.ofs_x || a.ofs_y != b.ofs_y) {
				different++;
			}
		}
	}
	lvgl_unlock();

	/* ASCII, the degree sign, the bullet and the symbols */
	zassert_true(count > 3 * 150, "Only %d characters", count);
	zassert_equal(different, 0, "%d differences", different);
	zassert_equal_ptr(reins_lvgl_font(REINS_LVGL_FONT_NORMAL), &reins_lvgl_montserrat_18);
}

/* The baking time is 30 minutes before. */
static void set_45_minutes(void)
{
	if (IS_ENABLED(CONFIG_OVEN_PAGE_TIMER_BUTTONS)) {
		for (int i = 0; i < 3; i++) {
			tap("longer");
		}
		return;
	}

	lvgl_lock();
	lv_slider_set_value(find("baking-time-control"), 45, LV_ANIM_OFF);
	lv_obj_send_event(find("baking-time-control"), LV_EVENT_VALUE_CHANGED, NULL);
	lvgl_unlock();
}

#ifdef CONFIG_OVEN_PAGE_TIMER_BUTTONS

/* Pixels that Chestnut draws around the widget with the focus */
#define FOCUS_FRAME 6

static void set_minutes(int minutes)
{
	struct oven *oven = reins_page_find("oven")->app->state;

	lvgl_lock();
	oven_set_minutes(oven, minutes);
	lvgl_unlock();
}

/**
 * @brief A short touch is one step, and a button that is held goes on
 *
 * The button does not add another step when the finger leaves it.
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_timer_hold)
{
	int minutes;

	open_page("oven/timer");
	expect("baking-time", "30 min");
	tap("longer");
	expect("baking-time", "35 min");
	tap("shorter");
	expect("baking-time", "30 min");

	/* LVGL reports a long press after 400 ms, and then again every 100 ms. */
	hold("longer", 450);
	expect("baking-time", "35 min");

	hold("longer", 1500);
	lvgl_lock();
	minutes = atoi(text_of("baking-time"));
	lvgl_unlock();
	zassert_between_inclusive(minutes, 35 + 8 * 5, 35 + 14 * 5);

	hold("shorter", 5000);
	expect("baking-time", "1 min");
}

/**
 * @brief The cook sets the baking time with keys: left and right select the button
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_timer_keys)
{
	open_page("oven/timer");
	move_focus_to("shorter");
	key(INPUT_KEY_RIGHT);
	zassert_true(has_focus("longer"));
	key(INPUT_KEY_ENTER);
	expect("baking-time", "35 min");
	key(INPUT_KEY_ENTER);
	expect("baking-time", "40 min");

	key(INPUT_KEY_LEFT);
	zassert_true(has_focus("shorter"));
	key(INPUT_KEY_ENTER);
	expect("baking-time", "35 min");
}

/**
 * @brief The longest baking time fits between the two buttons, also with the frame of the focus
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_timer_fits)
{
	lv_area_t shorter;
	lv_area_t minutes;
	lv_area_t longer;

	set_minutes(OVEN_MINUTES_MAX);
	open_page("oven/timer");
	k_sleep(SETTLE);
	lvgl_lock();
	lv_obj_get_coords(find("shorter"), &shorter);
	lv_obj_get_coords(find("baking-time"), &minutes);
	lv_obj_get_coords(find("longer"), &longer);
	lvgl_unlock();

	zassert_true(minutes.x1 - shorter.x2 > FOCUS_FRAME, "%d, %d", shorter.x2, minutes.x1);
	zassert_true(longer.x1 - minutes.x2 > FOCUS_FRAME, "%d, %d", minutes.x2, longer.x1);
}

#endif /* CONFIG_OVEN_PAGE_TIMER_BUTTONS */

/**
 * @brief A change of the language keeps the half-set timer and the focus
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_language_keeps_the_page)
{
	lv_obj_t *before_change;
	lv_obj_t *after_change;

	open_page("oven/timer");
	set_45_minutes();
	move_focus_to("start");
	expect("start", "Start");
	lvgl_lock();
	before_change = focused_below(lv_screen_active());
	lvgl_unlock();

	set_language("de");

	expect("status-title", "Timer");
	expect("baking-time", "45 min");
	lvgl_lock();
	after_change = focused_below(lv_screen_active());
	lvgl_unlock();
	zassert_equal_ptr(after_change, before_change);
	if (IS_ENABLED(CONFIG_OVEN_PAGE_TIMER_SLIDER)) {
		int32_t minutes;

		lvgl_lock();
		minutes = lv_slider_get_value(find("baking-time-control"));
		lvgl_unlock();
		zassert_equal(minutes, 45);
	}
}

/**
 * @brief A question that is open shows German, and the user can still answer it
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_language_keeps_the_question)
{
	struct baking_status status;

	baking_start(30);
	open_page("oven/timer");
	expect("start", "Stop");
	move_focus_to("start");
	key(INPUT_KEY_ENTER);
	expect("dialog-title", "Stop baking?");
	move_focus_to("dialog-yes");

	set_language("de");

	expect("dialog-title", "Backen beenden?");
	expect("dialog-text", "Die restliche Zeit geht verloren.");
	expect("dialog-yes", "Ja");
	expect("dialog-no", "Nein");
	expect("start", "Stopp");
	zassert_true(has_focus("dialog-yes"));

	key(INPUT_KEY_ENTER);
	zassert_ok(zbus_chan_read(&baking_channel, &status, K_SECONDS(1)));
	zassert_equal(status.left, 0, "The answer got lost");
	expect("start", "Start");
}

/**
 * @brief Texts with numbers follow the language, and so does the alarm
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_language_of_formatted_texts)
{
	const struct baking_status over = {.minutes = 2, .over = true};
	bool closed;

	open_page("oven/main");
	expect("target", "Target 180 °C");
	baking_start(30);
	sync();
	expect("baking-time", "30 min left");

	set_language("de");
	expect("status-title", "Ofen");
	expect("target", "Ziel 180 °C");
	expect("baking-time", "Noch 30 min");
	expect("open-timer", "Timer");

	/* The alarm of the oven sample, as if the time had run out */
	baking_stop();
	/* The service publishes on its own thread. */
	k_sleep(SETTLE);
	zassert_ok(zbus_chan_pub(&baking_channel, &over, K_SECONDS(1)));
	sync();
	expect("dialog-title", "Ofen");
	expect("dialog-text", "Die Backzeit von 2 Minuten ist um.");

	set_language("en");
	expect("dialog-title", "Oven");
	expect("dialog-text", "The baking time of 2 minutes is over.");
	expect("target", "Target 180 °C");
	/* The first key only shows the focus. */
	move_focus_to("dialog-ok");
	key(INPUT_KEY_ENTER);
	lvgl_lock();
	closed = lv_obj_find_by_name(lv_layer_top(), "dialog") == NULL;
	lvgl_unlock();
	zassert_true(closed, "The alarm is still open");
}

/**
 * @brief What the heater does is in the new language at once, and also after the next change
 *
 * @ingroup bridle_reins_oven_tests
 */
ZTEST(reins_oven, test_language_of_monitor)
{
	/* Until the oven has the target temperature */
	k_sleep(K_SECONDS(60));
	open_page("monitor");
	expect("state", "Holding");

	set_language("de");
	expect("state", "Hält");

	heater_set_target(100);
	k_sleep(SETTLE);
	expect("state", "Kühlt");

	set_language("en");
	expect("state", "Cooling");
}

ZTEST_SUITE(reins_oven, NULL, NULL, before, NULL, NULL);
