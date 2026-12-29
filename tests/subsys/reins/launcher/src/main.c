/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/device.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/reins.h>

/**
 * @defgroup bridle_reins_launcher_tests Reins Launcher Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Longer than LVGL needs to read the touch panel, to scroll and to draw */
#define SETTLE K_MSEC(600)

#define HAS_LAUNCHER IS_ENABLED(CONFIG_REINS_APP_LAUNCHER)

static const struct device *const touch = DEVICE_DT_GET(DT_CHOSEN(zephyr_touch));

/* The page of a test app that has opened last, or NULL */
static const struct reins_page *current;

static int tool_open(struct reins_page_context *ctx)
{
	current = ctx->page;

	return 0;
}

static void tool_close(struct reins_page_context *ctx)
{
	if (current == ctx->page) {
		current = NULL;
	}
}

#define TOOL_DEFINE(_name, _text, _order, ...)                                                     \
	REINS_TEXT_DEFINE(_name##_title, _text);                                                   \
	REINS_APP_DEFINE(_name, &_name##_title, "main", struct reins_no_state, .order = _order,    \
			 __VA_ARGS__);                                                             \
	REINS_PAGE_DEFINE(_name, main, &_name##_title, struct reins_no_state, .open = tool_open,   \
			  .close = tool_close)

/* Not in the order in which the user sees them. The first two have the same order. */
TOOL_DEFINE(tool01, "Zebra", 20);
TOOL_DEFINE(tool00, "Yak", 20);
TOOL_DEFINE(tool05, "Whale", 70);
TOOL_DEFINE(tool04, "Vole", 60);
TOOL_DEFINE(tool03, "Tiger", 50);
TOOL_DEFINE(tool02, "Swan", 40);
TOOL_DEFINE(tool06, "Rat", 80);
TOOL_DEFINE(tool07, "Quail", 90);
TOOL_DEFINE(secret, "Secret", 30, .hidden = true);

/* What the launcher has to show. The garage comes from another Zephyr module. */
static const struct {
	const char *page;
	const char *title;
} expected[] = {
	{"garage", "Garage"}, {"tool00", "Yak"},   {"tool01", "Zebra"},
	{"tool02", "Swan"},   {"tool03", "Tiger"}, {"tool04", "Vole"},
	{"tool05", "Whale"},  {"tool06", "Rat"},   {"tool07", "Quail"},
};

/*
 * Helpers
 */

/* Wait for the input thread and for the page change. */
static void sync(void)
{
	k_sleep(K_MSEC(10));
	k_work_queue_drain(lvgl_get_workqueue(), false);
}

static void key(uint16_t code)
{
	zassert_ok(input_report_key(NULL, code, 1, true, K_FOREVER));
	zassert_ok(input_report_key(NULL, code, 0, true, K_FOREVER));
	sync();
}

/* The list of the launcher. No page of this test has any widgets. */
static lv_obj_t *find_list(void)
{
	lv_obj_t *page = lv_obj_get_child(lv_screen_active(), 0);

	return lv_obj_get_child(page, 0);
}

static bool in_view(const lv_obj_t *row)
{
	lv_area_t area;

	lv_obj_get_coords(row, &area);

	return area.y1 >= 0 && area.y2 < lv_display_get_vertical_resolution(NULL);
}

static void tap(int32_t x, int32_t y)
{
	input_report_abs(touch, INPUT_ABS_X, x, false, K_FOREVER);
	input_report_abs(touch, INPUT_ABS_Y, y, false, K_FOREVER);
	input_report_key(touch, INPUT_BTN_TOUCH, 1, true, K_FOREVER);
	k_sleep(K_MSEC(150));
	input_report_key(touch, INPUT_BTN_TOUCH, 0, true, K_FOREVER);
	k_sleep(K_MSEC(150));
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	zassert_ok(reins_home());
	sync();
	if (HAS_LAUNCHER) {
		zassert_ok(reins_open("launcher", NULL, 0));
		sync();

		/* The home page remembers its focus, but each test has to start at the top. */
		lvgl_lock();
		lv_group_focus_obj(lv_obj_get_child(find_list(), 0));
		lvgl_unlock();
		/* Next to the rows, this only hides the focus. */
		tap(2, 2);
	}
	k_sleep(SETTLE);
}

/**
 * @brief Verify which page is the home page.
 *
 * @details
 * There is one image with the default configuration, one in which the product has chosen
 * another home page, and one without the launcher.
 *
 * Act:
 * - Go to the home page.
 *
 * Assert:
 * - With the default configuration, the home page is the launcher.
 * - In the other images, "tool01/main" opens.
 * - The launcher exists in the first two images.
 *
 * @see CONFIG_REINS_HOME
 *
 * @ingroup bridle_reins_launcher_tests
 */
ZTEST(reins_launcher, test_home)
{
	const struct reins_page *launcher = reins_page_find("launcher/main");

	zassert_equal(launcher != NULL, HAS_LAUNCHER);

	zassert_ok(reins_home());
	sync();
	if (launcher != NULL && reins_page_find(CONFIG_REINS_HOME) == launcher) {
		zassert_str_equal(CONFIG_REINS_HOME, "launcher");
		zassert_is_null(current);
	} else {
		zassert_equal_ptr(current, reins_page_find("tool01/main"));
	}
}

/**
 * @brief Verify that the launcher shows all apps in the right order.
 *
 * @details
 * Arrange:
 * - The image has eight apps of the test, in another order than their numbers, one hidden app,
 *   an app from another Zephyr module, and the launcher itself.
 *
 * Act:
 * - Open the launcher.
 *
 * Assert:
 * - It has one row for each app, sorted by order and then by name, with the title of the app.
 * - The hidden app and the launcher are not there.
 * - Not all rows fit on the display.
 *
 * @see reins_app::order
 * @see reins_app::hidden
 *
 * @ingroup bridle_reins_launcher_tests
 */
ZTEST(reins_launcher, test_rows)
{
	lv_obj_t *list;

	Z_TEST_SKIP_IFNDEF(CONFIG_REINS_APP_LAUNCHER);

	lvgl_lock();
	list = find_list();
	zassert_equal(lv_obj_get_child_count(list), ARRAY_SIZE(expected));
	ARRAY_FOR_EACH(expected, i) {
		lv_obj_t *title = lv_obj_get_child(lv_obj_get_child(list, i), 0);

		zassert_str_equal(lv_label_get_text(title), expected[i].title);
	}
	zassert_true(in_view(lv_obj_get_child(list, 0)));
	zassert_false(in_view(lv_obj_get_child(list, -1)));
	lvgl_unlock();
}

/**
 * @brief Verify that keys reach every app, also those below the end of the display.
 *
 * @details
 * Arrange:
 * - The launcher is open, and the focus is not visible yet, because there is a touch panel.
 *
 * Act:
 * - Press down once for each row, the first time only shows the focus.
 * - Press enter, and then back.
 *
 * Assert:
 * - After each step, the row with the focus is completely on the display.
 * - Enter opens the last app.
 * - After back, the last row has the focus again and is on the display.
 *
 * @ingroup bridle_reins_launcher_tests
 */
ZTEST(reins_launcher, test_keys)
{
	lv_obj_t *row;

	Z_TEST_SKIP_IFNDEF(CONFIG_REINS_APP_LAUNCHER);

	ARRAY_FOR_EACH(expected, i) {
		key(INPUT_KEY_DOWN);
		k_sleep(SETTLE);
		lvgl_lock();
		row = lv_obj_get_child(find_list(), i);
		zassert_true(lv_obj_has_state(row, LV_STATE_FOCUS_KEY), "Row %zu", i);
		zassert_true(in_view(row), "Row %zu", i);
		lvgl_unlock();
	}

	key(INPUT_KEY_ENTER);
	zassert_equal_ptr(current, reins_page_find("tool07/main"));

	key(INPUT_KEY_ESC);
	k_sleep(SETTLE);
	lvgl_lock();
	row = lv_obj_get_child(find_list(), -1);
	zassert_true(lv_obj_has_state(row, LV_STATE_FOCUS_KEY));
	zassert_true(in_view(row));
	lvgl_unlock();
}

/**
 * @brief Verify that a touch opens an app.
 *
 * @details
 * Arrange:
 * - The launcher is open.
 *
 * Act:
 * - Tap the second row.
 *
 * Assert:
 * - The app of this row opens.
 *
 * @ingroup bridle_reins_launcher_tests
 */
ZTEST(reins_launcher, test_touch)
{
	lv_area_t area;

	Z_TEST_SKIP_IFNDEF(CONFIG_REINS_APP_LAUNCHER);

	lvgl_lock();
	lv_obj_get_coords(lv_obj_get_child(find_list(), 1), &area);
	lvgl_unlock();

	tap((area.x1 + area.x2) / 2, (area.y1 + area.y2) / 2);
	zassert_equal_ptr(current, reins_page_find("tool00/main"));
}

/**
 * @brief Verify that every app of the launcher opens with its row.
 *
 * @details
 * Arrange:
 * - The launcher is open.
 *
 * Act:
 * - Click each row, and open the launcher again in between.
 *
 * Assert:
 * - Each row opens the default page of its app. The page of the other module does not tell
 *   the test that it is open, so there the launcher is just not visible any more.
 *
 * @ingroup bridle_reins_launcher_tests
 */
ZTEST(reins_launcher, test_open_all)
{
	Z_TEST_SKIP_IFNDEF(CONFIG_REINS_APP_LAUNCHER);

	ARRAY_FOR_EACH(expected, i) {
		const struct reins_page *page = reins_page_find(expected[i].page);

		lvgl_lock();
		zassert_not_null(find_list(), "The launcher is not open");
		lv_obj_send_event(lv_obj_get_child(find_list(), i), LV_EVENT_CLICKED, NULL);
		lvgl_unlock();
		sync();

		lvgl_lock();
		zassert_is_null(find_list(), "%s has not opened", expected[i].page);
		lvgl_unlock();
		zassert_true(i == 0 || current == page, "%s has not opened", expected[i].page);

		/* Going back is not enough if this app is the home page. */
		zassert_ok(reins_open("launcher", NULL, 0));
		sync();
	}
}

ZTEST_SUITE(reins_launcher, NULL, NULL, before, NULL, NULL);
