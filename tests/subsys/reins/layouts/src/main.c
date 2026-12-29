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

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/layout.h>
#include <bridle/reins/reins.h>

#include "widget_memory.h"

/**
 * @defgroup bridle_reins_layouts_tests Reins Layouts Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Longer than LVGL needs to read the touch panel and to draw */
#define SETTLE K_MSEC(150)

/* The snippet reins-sim has keys for back and home, and the other image has none. */
#define HAS_KEYS DT_HAS_COMPAT_STATUS_OKAY(bridle_reins_actions)

static const struct device *const touch = DEVICE_DT_GET(DT_CHOSEN(zephyr_touch));

/* The page that has opened last, and the main part of its layout */
static const struct reins_page_context *current;
static lv_obj_t *main_part;

/* The page keeps the action back for itself. */
static bool intercept_back;
static int intercepted;

REINS_TEXT_DEFINE(desk_title, "Desk");

static void nothing(lv_event_t *event)
{
	ARG_UNUSED(event);
}

static const struct buckle_button buttons[] = {
	{.id = "yes", .title = "Yes", .clicked = nothing},
	{.id = "no", .title = "No", .clicked = nothing},
	{.id = "maybe", .title = "Maybe", .clicked = nothing},
};

static int finish_open(struct reins_page_context *ctx, lv_obj_t *obj)
{
	current = ctx;
	main_part = obj;

	return obj != NULL ? 0 : -ENOMEM;
}

static int list_open(struct reins_page_context *ctx)
{
	return finish_open(ctx, reins_layout_list(ctx));
}

static int two_open(struct reins_page_context *ctx)
{
	return finish_open(ctx, reins_layout_content(ctx, buttons, 2));
}

static int none_open(struct reins_page_context *ctx)
{
	return finish_open(ctx, reins_layout_content(ctx, NULL, 0));
}

static int plain_open(struct reins_page_context *ctx)
{
	return finish_open(ctx, reins_layout_plain(ctx));
}

static bool plain_action(struct reins_page_context *ctx, reins_action_t action)
{
	ARG_UNUSED(ctx);

	if (intercept_back && action == REINS_ACTION_BACK) {
		intercepted++;
		return true;
	}

	return false;
}

REINS_APP_DEFINE(desk, &desk_title, "home", struct reins_no_state);
REINS_PAGE_DEFINE(desk, home, &desk_title, struct reins_no_state, .open = list_open);
REINS_PAGE_DEFINE(desk, list, &desk_title, struct reins_no_state, .open = list_open);
REINS_PAGE_DEFINE(desk, two, &desk_title, struct reins_no_state, .open = two_open);
REINS_PAGE_DEFINE(desk, none, &desk_title, struct reins_no_state, .open = none_open);
REINS_PAGE_DEFINE(desk, plain, &desk_title, struct reins_no_state, .open = plain_open,
		  .action = plain_action);

/*
 * Helpers
 */

static void sync(void)
{
	k_work_queue_drain(lvgl_get_workqueue(), false);
}

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	sync();
	zassert_equal_ptr(current->page, reins_page_find(name));
}

/* The bar at the bottom, or NULL */
static lv_obj_t *find_bar(void)
{
	return lv_obj_get_child(reins_lvgl_container(current), 1);
}

static void tap(lv_obj_t *obj)
{
	lv_area_t area;

	lvgl_lock();
	lv_obj_update_layout(obj);
	lv_obj_get_coords(obj, &area);
	lvgl_unlock();

	input_report_abs(touch, INPUT_ABS_X, (area.x1 + area.x2) / 2, false, K_FOREVER);
	input_report_abs(touch, INPUT_ABS_Y, (area.y1 + area.y2) / 2, false, K_FOREVER);
	input_report_key(touch, INPUT_BTN_TOUCH, 1, true, K_FOREVER);
	k_sleep(SETTLE);
	input_report_key(touch, INPUT_BTN_TOUCH, 0, true, K_FOREVER);
	k_sleep(SETTLE);
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	intercept_back = false;
	intercepted = 0;
	zassert_ok(reins_home());
	sync();
}

/**
 * @brief Verify that each layout divides the page correctly.
 *
 * @details
 * One image has keys for back and home. In the other one, each page except for the home page
 * needs a button that leads back.
 *
 * Arrange:
 * - The home page "desk/home" is open.
 *
 * Act:
 * - Open one page for each layout: a list, content with two buttons, content without buttons,
 *   and a plain page. Go home in between.
 *
 * Assert:
 * - The home page has no bar at the bottom.
 * - With keys, only the page with two buttons has a bar, with exactly these two.
 * - Without keys, each page has a bar with one more button.
 * - The main part is as wide as the page and reaches from the top to the bar.
 *   Without a bar, it reaches to the bottom.
 *
 * @see reins_layout_list()
 * @see reins_layout_content()
 * @see reins_layout_plain()
 *
 * @ingroup bridle_reins_layouts_tests
 */
ZTEST(reins_layouts, test_structure)
{
	static const struct {
		const char *page;
		uint32_t buttons;
	} cases[] = {{"desk/home", 0},
		     {"desk/list", 0},
		     {"desk/two", 2},
		     {"desk/none", 0},
		     {"desk/plain", 0}};

	ARRAY_FOR_EACH(cases, i) {
		const char *name = cases[i].page;
		uint32_t expected = cases[i].buttons;
		int32_t bar_height = 0;
		lv_obj_t *container;
		lv_obj_t *bar;

		if (i > 0) {
			open_page(name);
			if (!HAS_KEYS) {
				/* The button that leads back */
				expected++;
			}
		}

		lvgl_lock();
		container = reins_lvgl_container(current);
		bar = find_bar();
		lv_obj_update_layout(container);
		zassert_equal(bar != NULL, expected > 0, "Wrong bar on %s", name);
		if (bar != NULL) {
			zassert_equal(lv_obj_get_child_count(bar), expected);
			bar_height = lv_obj_get_height(bar);
			zassert_equal(lv_obj_get_y(bar) + bar_height, lv_obj_get_height(container));
			zassert_equal(lv_obj_get_width(bar), lv_obj_get_width(container));
		}
		zassert_equal(lv_obj_get_y(main_part), 0);
		zassert_equal(lv_obj_get_width(main_part), lv_obj_get_width(container));
		zassert_equal(lv_obj_get_height(main_part),
			      lv_obj_get_height(container) - bar_height, "%s", name);
		lvgl_unlock();

		zassert_ok(reins_home());
		sync();
	}
}

/**
 * @brief Verify that touching the button leads back, like a key for back.
 *
 * @details
 * Only for the image without keys.
 *
 * Arrange:
 * - Open "desk/list" and from there "desk/plain".
 *
 * Act:
 * - Let the page intercept the action back, and tap the button.
 * - Do not intercept it any more, and tap it again.
 * - Tap the button of "desk/list".
 *
 * Assert:
 * - The first time, the page gets the action and stays open.
 * - Then "desk/list" opens, and after that the home page.
 *
 * @see reins_needs_back_button()
 * @see reins_page::action
 *
 * @ingroup bridle_reins_layouts_tests
 */
ZTEST(reins_layouts, test_touch_back)
{
	if (HAS_KEYS) {
		ztest_test_skip();
	}

	open_page("desk/list");
	open_page("desk/plain");

	intercept_back = true;
	tap(lv_obj_get_child(find_bar(), 0));
	zassert_equal(intercepted, 1);
	zassert_equal_ptr(current->page, reins_page_find("desk/plain"));

	intercept_back = false;
	tap(lv_obj_get_child(find_bar(), 0));
	zassert_equal_ptr(current->page, reins_page_find("desk/list"));

	tap(lv_obj_get_child(find_bar(), 0));
	zassert_equal_ptr(current->page, reins_page_find("desk/home"));
}

static lv_obj_t *create_list(void)
{
	return reins_layout_list(current);
}

static lv_obj_t *create_content(void)
{
	return reins_layout_content(current, buttons, 2);
}

static lv_obj_t *create_plain(void)
{
	return reins_layout_plain(current);
}

/**
 * @brief Verify that a layout without enough memory fails and leaves nothing behind.
 *
 * @details
 * Arrange:
 * - "desk/plain" is open, and its container is empty.
 * - Create and delete each layout once, so that LVGL has its own memory.
 *
 * Act:
 * - Use up all widget memory, except for one free piece. Its size grows from 0 to 12 KB.
 * - Each time, create a layout.
 * - Create a content layout with three buttons.
 *
 * Assert:
 * - Nothing is created with 0 bytes, and everything with 12 KB.
 * - If a layout returns NULL, the container is empty, also if the main part was possible.
 * - After each step, exactly as much memory is in use as before.
 * - Three buttons are too many, and also leave the container empty.
 *
 * @see reins_layout_content()
 *
 * @ingroup bridle_reins_layouts_tests
 */
ZTEST(reins_layouts, test_out_of_memory)
{
	static lv_obj_t *(*const create[])(void) = {create_list, create_content, create_plain};
	lv_obj_t *container;

	open_page("desk/plain");
	lvgl_lock();
	container = reins_lvgl_container(current);
	lv_obj_clean(container);

	ARRAY_FOR_EACH(create, i) {
		lv_obj_t *obj = create[i]();
		size_t start;

		zassert_not_null(obj);
		lv_obj_clean(container);
		start = widget_memory_used();

		for (size_t size = 0; size <= 12288; size += 48) {
			widget_memory_leave(size);
			obj = create[i]();
			zassert_true(size > 0 || obj == NULL);
			zassert_true(size < 12288 || obj != NULL);
			zassert_true(obj != NULL || lv_obj_get_child_count(container) == 0,
				     "Something is left with %zu free", size);
			lv_obj_clean(container);
			widget_memory_release();
			zassert_equal(widget_memory_used(), start,
				      "%zu bytes instead of %zu, with %zu free",
				      widget_memory_used(), start, size);
		}
	}

	zassert_is_null(reins_layout_content(current, buttons, 3));
	zassert_equal(lv_obj_get_child_count(container), 0);
	lvgl_unlock();
}

ZTEST_SUITE(reins_layouts, NULL, NULL, before, NULL, NULL);
