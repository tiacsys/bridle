/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log_backend.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/backends/lvgl_status_bar.h>
#include <bridle/reins/backends/lvgl_theme.h>
#include <bridle/reins/reins.h>

#include "widget_memory.h"

/*
 * The bar of Bridle on a display with 240 x 240 pixels and touch. There is one image for
 * each kind of control.
 */

/* Longer than LVGL needs to read the touch panel and to draw */
#define SETTLE K_MSEC(150)

#define HEIGHT CONFIG_REINS_STATUS_BAR_HEIGHT

/* A page change with its transition, and a bit more */
#ifdef CONFIG_REINS_TRANSITION_DURATION
#define TRANSITION K_MSEC(CONFIG_REINS_TRANSITION_DURATION + 10)
#else
#define TRANSITION K_NO_WAIT
#endif

#define CONTROL_BACK IS_ENABLED(CONFIG_REINS_STATUS_BAR_CONTROL_BACK)
#define HAS_CONTROL  !IS_ENABLED(CONFIG_REINS_STATUS_BAR_CONTROL_NOTHING)

static const struct device *const touch = DEVICE_DT_GET(DT_CHOSEN(zephyr_touch));

/* The page that has opened last, and its container */
static const struct reins_page *current;
static lv_obj_t *container;

static int clicks;
static bool intercept_back;
static int intercepted;

/* The texts of the items, starting with the highest priority */
static const char *texts[4];

static const char *text0(void)
{
	return texts[0];
}

static const char *text1(void)
{
	return texts[1];
}

static const char *text2(void)
{
	return texts[2];
}

static const char *text3(void)
{
	return texts[3];
}

REINS_STATUS_ITEM_DEFINE(second, 30, text1);
REINS_STATUS_ITEM_DEFINE(first, 40, text0);
REINS_STATUS_ITEM_DEFINE(fourth, 10, text3);
REINS_STATUS_ITEM_DEFINE(third, 20, text2);

/*
 * Log backend that counts the warnings, for example of the memory check
 */

static atomic_t warnings;

static void count_process(const struct log_backend *const backend, union log_msg_generic *msg)
{
	ARG_UNUSED(backend);

	if (log_msg_get_level(&msg->log) == LOG_LEVEL_WRN) {
		atomic_inc(&warnings);
	}
}

static void count_panic(const struct log_backend *const backend)
{
	ARG_UNUSED(backend);
}

static const struct log_backend_api count_api = {
	.process = count_process,
	.panic = count_panic,
};

LOG_BACKEND_DEFINE(count_backend, count_api, true);

/*
 * Test app
 */

REINS_TEXT_DEFINE(house_title, "House");
REINS_TEXT_DEFINE(long_title, "Größenverhältnisse überprüfen");

static void clicked(lv_event_t *event)
{
	ARG_UNUSED(event);

	clicks++;
}

/* A button that fills the upper half of the page */
static int room_open(struct reins_page_context *ctx)
{
	lv_obj_t *button = lv_button_create(reins_lvgl_container(ctx));

	if (button == NULL) {
		return -ENOMEM;
	}
	lv_obj_set_size(button, LV_PCT(100), LV_PCT(50));
	lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, NULL);

	current = ctx->page;
	container = reins_lvgl_container(ctx);

	return 0;
}

static bool room_action(struct reins_page_context *ctx, reins_action_t action)
{
	ARG_UNUSED(ctx);

	if (intercept_back && action == REINS_ACTION_BACK) {
		intercepted++;
		return true;
	}

	return false;
}

static int broken_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return -EIO;
}

REINS_APP_DEFINE(house, &house_title, "hall", struct reins_no_state);
REINS_PAGE_DEFINE(house, hall, &house_title, struct reins_no_state, .open = room_open);
REINS_PAGE_DEFINE(house, kitchen, &long_title, struct reins_no_state, .open = room_open,
		  .action = room_action);
REINS_PAGE_DEFINE(house, cellar, &house_title, struct reins_no_state, .open = room_open,
		  .hide_status_bar = true);
REINS_PAGE_DEFINE(house, broken, &house_title, struct reins_no_state, .open = broken_open);

/*
 * Helpers
 */

static void sync(void)
{
	k_work_queue_drain(lvgl_get_workqueue(), false);
	k_sleep(TRANSITION);
	k_work_queue_drain(lvgl_get_workqueue(), false);
}

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	sync();
}

static void refresh(void)
{
	reins_status_bar_refresh();
	sync();
}

/* The bar is older than all pages. */
static lv_obj_t *find_bar(void)
{
	return lv_obj_get_child(lv_screen_active(), 0);
}

static lv_obj_t *find_title(void)
{
	return lv_obj_get_child(lv_obj_get_child(find_bar(), 0), -1);
}

/* An item, 0 has the highest priority and is the last one in the bar */
static lv_obj_t *find_item(int number)
{
	return lv_obj_get_child(find_bar(), -1 - number);
}

static bool is_shown(const lv_obj_t *label, const char *text)
{
	return lv_obj_is_visible(label) && strcmp(lv_label_get_text(label), text) == 0;
}

static void assert_title(const char *text)
{
	lvgl_lock();
	zassert_true(is_shown(find_title(), text), "The title is %s instead of %s",
		     lv_label_get_text(find_title()), text);
	lvgl_unlock();
}

static void tap(int32_t x, int32_t y)
{
	input_report_abs(touch, INPUT_ABS_X, x, false, K_FOREVER);
	input_report_abs(touch, INPUT_ABS_Y, y, false, K_FOREVER);
	input_report_key(touch, INPUT_BTN_TOUCH, 1, true, K_FOREVER);
	k_sleep(SETTLE);
	input_report_key(touch, INPUT_BTN_TOUCH, 0, true, K_FOREVER);
	k_sleep(SETTLE);
	/* The tap can change the page. */
	sync();
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	memset(texts, 0, sizeof(texts));
	intercept_back = false;
	intercepted = 0;
	zassert_ok(reins_home());
	sync();
	refresh();
	k_sleep(SETTLE);
	clicks = 0;
	atomic_clear(&warnings);
}

/**
 * @brief Verify that a page gets the space below the bar, or the whole display.
 *
 * @details
 * Act:
 * - Open "house/kitchen", then "house/cellar", which hides the bar, and go home.
 *
 * Assert:
 * - The bar is at the top, as wide as the display and as high as in Kconfig.
 * - The container of the page begins below it and reaches to the bottom.
 * - On "house/cellar", the bar is hidden, and the container is as large as the display.
 *
 * @see reins_page::hide_status_bar
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_display, test_space)
{
	static const struct {
		const char *page;
		int32_t top;
	} cases[] = {{"house/kitchen", HEIGHT}, {"house/cellar", 0}, {"house/hall", HEIGHT}};

	ARRAY_FOR_EACH_PTR(cases, c) {
		open_page(c->page);

		lvgl_lock();
		lv_obj_update_layout(lv_screen_active());
		zassert_equal(lv_obj_is_visible(find_bar()), c->top > 0, "%s", c->page);
		zassert_equal(lv_obj_get_y(find_bar()), 0);
		zassert_equal(lv_obj_get_width(find_bar()), 240);
		zassert_equal(lv_obj_get_height(find_bar()), HEIGHT);
		zassert_equal(lv_obj_get_y(container), c->top, "%s", c->page);
		zassert_equal(lv_obj_get_width(container), 240);
		zassert_equal(lv_obj_get_height(container), 240 - c->top, "%s", c->page);
		lvgl_unlock();
	}
}

/**
 * @brief Verify that touching the control or the title leads home or back.
 *
 * @details
 * Arrange:
 * - Open "house/cellar" and from there "house/kitchen", so home and back are different.
 *
 * Act:
 * - Tap the upper left corner of the display.
 * - Open both pages again, and tap the end of the title, at the lower edge of the bar.
 *
 * Assert:
 * - With the control home, "house/hall" opens both times, and with back "house/cellar".
 * - Without a control, nothing happens.
 *
 * @see CONFIG_REINS_STATUS_BAR_CONTROL_HOME
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_display, test_touch_control)
{
	const struct reins_page *expected = reins_page_find(!HAS_CONTROL   ? "house/kitchen"
							    : CONTROL_BACK ? "house/cellar"
									   : "house/hall");

	open_page("house/cellar");
	open_page("house/kitchen");
	tap(1, 1);
	zassert_equal_ptr(current, expected);

	zassert_ok(reins_home());
	open_page("house/cellar");
	open_page("house/kitchen");
	tap(200, HEIGHT - 1);
	zassert_equal_ptr(current, expected);
	zassert_equal(clicks, 0);
}

/**
 * @brief Verify that the bar does not react on the home page, and not to a touch below it.
 *
 * @details
 * Act:
 * - Tap the bar on the home page.
 * - Open "house/kitchen", and tap the first line of pixels below the bar.
 *
 * Assert:
 * - The home page has no control and stays open.
 * - The button of the page gets the touch, and the page stays open.
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_display, test_touch_elsewhere)
{
	lvgl_lock();
	zassert_equal(lv_obj_get_child_count(lv_obj_get_child(find_bar(), 0)), HAS_CONTROL ? 2 : 1);
	zassert_equal(lv_obj_is_visible(lv_obj_get_child(lv_obj_get_child(find_bar(), 0), 0)),
		      !HAS_CONTROL);
	lvgl_unlock();
	tap(1, 1);
	zassert_equal_ptr(current, reins_page_find("house/hall"));
	zassert_equal(clicks, 0);

	open_page("house/kitchen");
	k_sleep(SETTLE);
	tap(10, HEIGHT);
	zassert_equal_ptr(current, reins_page_find("house/kitchen"));
	zassert_equal(clicks, 1);
}

/**
 * @brief Verify that a page can intercept the control back, like a key for back.
 *
 * @details
 * Only for the image with this control.
 *
 * Act:
 * - Open "house/kitchen", which intercepts the action, and tap the control.
 *
 * Assert:
 * - The page gets the action and stays open.
 *
 * @see reins_page::action
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_display, test_intercept_back)
{
	if (!CONTROL_BACK) {
		ztest_test_skip();
	}

	intercept_back = true;
	open_page("house/kitchen");
	tap(1, 1);
	zassert_equal(intercepted, 1);
	zassert_equal_ptr(current, reins_page_find("house/kitchen"));
}

/**
 * @brief Verify that nothing in the bar can have the focus.
 *
 * @details
 * Act:
 * - Go through all widgets of the bar on "house/kitchen", with all items visible.
 *
 * Assert:
 * - None of them belongs to a group, the list of LVGL for the focus.
 *
 * @ingroup bridle_reins_status_bar_tests
 */
static lv_obj_tree_walk_res_t check_group(lv_obj_t *obj, void *user_data)
{
	int *count = user_data;

	zassert_is_null(lv_obj_get_group(obj));
	(*count)++;

	return LV_OBJ_TREE_WALK_NEXT;
}

ZTEST(reins_status_bar_display, test_no_focus)
{
	int count = 0;

	open_page("house/kitchen");
	lvgl_lock();
	lv_obj_tree_walk(find_bar(), check_group, &count);
	lvgl_unlock();
	/* The bar, the area, the title and the items */
	zassert_true(count >= 3 + ARRAY_SIZE(texts));
}

/**
 * @brief Verify what happens if there are more items than fit, together with a long title.
 *
 * @details
 * Arrange:
 * - Open "house/kitchen". Its title is too long for the display.
 *
 * Act:
 * - Give a text to more and more items, starting with the lowest priority.
 * - Give the most important one a text that is wider than the display.
 * - Hide all items again.
 *
 * Assert:
 * - The title always begins with the same letters, ends with dots, and gets at least 40 % of
 *   the display after the control.
 * - If an item is hidden because of the space, all items with a lower priority are hidden, too,
 *   even if they would fit.
 * - The most important one is at the end. No two parts overlap, and all of them are on the
 *   display.
 *
 * @see REINS_STATUS_ITEM_DEFINE()
 *
 * @ingroup bridle_reins_status_bar_tests
 */
static void check_layout(const char *step, uint32_t shown)
{
	int32_t end = 240;
	lv_area_t area;
	const char *title;

	lvgl_lock();
	lv_obj_update_layout(find_bar());
	for (int i = 0; i < ARRAY_SIZE(texts); i++) {
		zassert_equal(lv_obj_is_visible(find_item(i)), (shown & BIT(i)) != 0, "%s: item %d",
			      step, i);
		if ((shown & BIT(i)) == 0) {
			continue;
		}
		zassert_str_equal(lv_label_get_text(find_item(i)), texts[i]);
		lv_obj_get_coords(find_item(i), &area);
		zassert_true(area.x2 < end, "%s: item %d", step, i);
		end = area.x1;
	}

	lv_obj_get_coords(find_title(), &area);
	title = lv_label_get_text(find_title());
	zassert_true(area.x2 < end, "%s: the title overlaps", step);
	zassert_mem_equal(title, "Grö", strlen("Grö"), "%s: %s", step, title);
	zassert_str_equal(&title[strlen(title) - 3], "...", "%s: %s", step, title);
	/* One more letter would be up to 16 pixels wide. */
	zassert_true(lv_area_get_width(&area) > (240 - area.x1 - 16) * 40 / 100 - 16, "%s: %s",
		     step, title);
	lvgl_unlock();
}

ZTEST(reins_status_bar_display, test_not_enough_space)
{
	open_page("house/kitchen");
	check_layout("no item", 0);

	texts[3] = "4.";
	refresh();
	check_layout("one item", BIT(3));

	texts[2] = "3.";
	texts[1] = "2.";
	refresh();
	check_layout("three items", BIT(3) | BIT(2) | BIT(1));

	/* This one takes the space of the others, but there is still some left. */
	texts[0] = "12:45";
	texts[1] = "Second item";
	refresh();
	check_layout("second item too wide", BIT(0));

	texts[0] = "This is much too wide for the display";
	refresh();
	check_layout("first item too wide", 0);

	/* The same as no text */
	memset(texts, 0, sizeof(texts));
	texts[0] = "";
	refresh();
	check_layout("empty", 0);
}

/**
 * @brief Verify that a title is never cut inside a character.
 *
 * @details
 * The title contains letters that need two bytes.
 *
 * Act:
 * - Make the item wider step by step, so that the title gets shorter.
 *
 * Assert:
 * - Without the dots, the title is the beginning of the full title, and the next byte starts
 *   a new character.
 * - The title gets shorter at least five times.
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_display, test_cut_characters)
{
	static const char text[] = "................";
	const char *full = long_title.english;
	size_t last = SIZE_MAX;
	int changes = 0;

	open_page("house/kitchen");
	for (size_t i = strlen(text); i > 0; i--) {
		const char *title;
		size_t length;

		texts[0] = &text[i - 1];
		refresh();

		lvgl_lock();
		title = lv_label_get_text(find_title());
		length = strlen(title) - 3;
		zassert_mem_equal(title, full, length, "%s", title);
		zassert_not_equal((uint8_t)full[length] & 0xc0, 0x80, "%s", title);
		lvgl_unlock();

		changes += length < last;
		last = length;
	}
	zassert_true(changes >= 5, "%d changes", changes);
}

/**
 * @brief Verify that the bar still belongs to the visible page if another one does not open.
 *
 * @details
 * Act:
 * - Open "house/broken" from the home page and from "house/cellar".
 *
 * Assert:
 * - The title of the home page is still there.
 * - "house/cellar" still hides the bar.
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_display, test_page_does_not_open)
{
	assert_title("House");
	open_page("house/broken");
	assert_title("House");

	open_page("house/cellar");
	open_page("house/broken");
	lvgl_lock();
	zassert_false(lv_obj_is_visible(find_bar()));
	lvgl_unlock();
}

/**
 * @brief Verify that the bar keeps no more widget memory when its texts change.
 *
 * @details
 * Otherwise, the memory check would blame a page for it.
 *
 * Arrange:
 * - Show a text in each item once, and hide them again. LVGL enlarges its list of labels that
 *   have to be drawn, and keeps this memory.
 * - Wait until LVGL has drawn, and measure the memory in use.
 *
 * Act:
 * - Give a short text to the items, then long ones.
 * - Open "house/kitchen" with its long title, "house/cellar" without the bar, and go home. Do
 *   this twice, with other items the second time.
 *
 * Assert:
 * - Each time, exactly as much memory is in use as before.
 * - The memory check does not warn. For it, the containers with and without the bar must need
 *   the same memory.
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_display, test_memory)
{
	static const char *const steps[] = {NULL, "1", "12:45", "A longer text", NULL};
	size_t start = 0;

	ARRAY_FOR_EACH(texts, i) {
		texts[i] = "All";
	}
	refresh();
	open_page("house/kitchen");
	zassert_ok(reins_home());
	sync();

	ARRAY_FOR_EACH(steps, step) {
		ARRAY_FOR_EACH(texts, i) {
			texts[i] = steps[step];
		}
		refresh();
		k_sleep(SETTLE);
		if (step == 0) {
			start = widget_memory_used();
		}
		zassert_equal(widget_memory_used(), start, "%zu bytes instead of %zu, step %zu",
			      widget_memory_used(), start, step);
	}

	for (int i = 0; i < 2; i++) {
		open_page("house/kitchen");
		texts[0] = "12:45";
		refresh();
		open_page("house/cellar");
		open_page("house/kitchen");
		zassert_ok(reins_home());
		sync();
	}
	k_sleep(SETTLE);
	zassert_equal(atomic_get(&warnings), 0);
	zassert_equal(widget_memory_used(), start, "%zu bytes instead of %zu", widget_memory_used(),
		      start);
}

/**
 * @brief Verify that the bar does not change while another thread holds the lock of LVGL.
 *
 * @details
 * The timer handler of LVGL takes the same lock on the UI thread. It is off during this test.
 * Otherwise it could keep the UI thread waiting, and Reins would not even get to its own lock.
 *
 * Arrange:
 * - The first item shows "Old".
 * - The timer handler of LVGL is off, and the thread of the test holds the lock.
 *
 * Act:
 * - Give the item the text "New", request a refresh, and give the UI thread time to work.
 * - Release the lock.
 *
 * Assert:
 * - The item shows "Old" until the lock is released, and then "New".
 *
 * @see reins_status_bar_refresh()
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_display, test_lock)
{
	bool old;
	bool new;

	texts[0] = "Old";
	refresh();
	lvgl_timer_handler_pause();
	sync();

	lvgl_lock();
	texts[0] = "New";
	reins_status_bar_refresh();
	k_sleep(SETTLE);
	old = is_shown(find_item(0), "Old");
	lvgl_unlock();
	sync();

	lvgl_lock();
	new = is_shown(find_item(0), "New");
	lvgl_unlock();
	lvgl_timer_handler_resume();

	zassert_true(old, "The status bar did not wait");
	zassert_true(new);
}

/**
 * @brief Verify that creating the bar without enough memory fails, and does not stop the device.
 *
 * @details
 * Arrange:
 * - A second, empty bar.
 *
 * Act:
 * - Use up all widget memory, except for one free piece. Its size grows from 0 to 16 KB.
 * - Each time, create the content of the second bar, and delete it again.
 * - Create the content of the real bar again.
 *
 * Assert:
 * - It fails with 0 bytes with -ENOMEM, and works with 16 KB.
 * - Each time, exactly as much memory is in use as before.
 *
 * @see reins_lvgl_status_bar::create
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_display, test_out_of_memory)
{
	lv_obj_t *bar;
	size_t start;

	lvgl_lock();
	bar = lv_obj_create(lv_screen_active());
	/* Once before measuring, so that LVGL and the bar have their own memory. */
	zassert_ok(reins_lvgl_status_bar.create(bar));
	lv_obj_clean(bar);
	start = widget_memory_used();

	for (size_t size = 0; size <= 16384; size += 64) {
		int ret;

		widget_memory_leave(size);
		ret = reins_lvgl_status_bar.create(bar);
		zassert_true(ret == 0 || ret == -ENOMEM);
		zassert_true(size > 0 || ret != 0);
		zassert_true(size < 16384 || ret == 0);
		lv_obj_clean(bar);
		widget_memory_release();
		zassert_equal(widget_memory_used(), start,
			      "%zu bytes instead of %zu, with %zu free", widget_memory_used(),
			      start, size);
	}
	lv_obj_delete(bar);

	lv_obj_clean(find_bar());
	zassert_ok(reins_lvgl_status_bar.create(find_bar()));
	lvgl_unlock();
	refresh();
	assert_title("House");
}

static uint16_t read_pixel(uint16_t x, uint16_t y)
{
	uint16_t pixel = 0;
	const struct display_buffer_descriptor desc = {
		.buf_size = sizeof(pixel),
		.width = 1,
		.height = 1,
		.pitch = 1,
	};

	(void)display_read(DEVICE_DT_GET(DT_CHOSEN(zephyr_display)), x, y, &desc, &pixel);

	return pixel;
}

/**
 * @brief Verify that the status bar keeps its place during a transition.
 *
 * @details
 * "house/cellar" hides the bar. The upper half of each page is a button in the primary color.
 * Only for the image with transitions.
 *
 * Act:
 * - Open "house/kitchen", "house/cellar" and "house/kitchen" again with an argument, and go back
 *   three times. Look at the display after 30 ms, and at the end.
 *
 * Assert:
 * - The bar is always at the same place.
 * - If the page that moves has a bar, the bar is visible on its whole width.
 * - If "house/cellar" moves, it covers the bar on the right. On the left, the bar is still
 *   visible.
 * - At the end, the bar is only hidden on "house/cellar".
 *
 * @see CONFIG_REINS_TRANSITION_SLIDE
 *
 * @ingroup bridle_reins_status_bar_tests
 */
ZTEST(reins_status_bar_display, test_transition)
{
	/* The page to open, or NULL to go back */
	static const struct {
		const char *page;
		bool covered;
		bool visible_after;
	} cases[] = {
		{"house/kitchen", false, true},
		{"house/cellar", true, false},
		{"house/kitchen", false, true},
		{NULL, false, false},
		{NULL, true, true},
		{NULL, false, true},
	};
	uint16_t bar = lv_color_to_u16(reins_lvgl_color(REINS_LVGL_COLOR_SURFACE));
	uint16_t page = lv_color_to_u16(reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY));

	if (IS_ENABLED(CONFIG_REINS_TRANSITION_NONE)) {
		ztest_test_skip();
	}

	ARRAY_FOR_EACH(cases, i) {
		int arg = i;
		uint16_t left;
		uint16_t right;
		uint32_t children;
		bool visible;
		lv_area_t area;

		zassert_ok(cases[i].page != NULL ? reins_open(cases[i].page, &arg, sizeof(arg))
						 : reins_back());
		k_sleep(K_MSEC(30));
		lvgl_lock();
		lv_refr_now(NULL);
		children = lv_obj_get_child_count(lv_screen_active());
		left = read_pixel(1, 1);
		right = read_pixel(230, HEIGHT / 2);
		lvgl_unlock();
		zassert_equal(children, 3, "Step %d has no transition", (int)i);
		zassert_equal(left, bar, "Step %d: %x", (int)i, left);
		zassert_equal(right == page, cases[i].covered, "Step %d: %x", (int)i, right);
		zassert_equal(right == bar, !cases[i].covered, "Step %d: %x", (int)i, right);

		sync();
		lvgl_lock();
		lv_refr_now(NULL);
		visible = lv_obj_is_visible(find_bar());
		lv_obj_get_coords(find_bar(), &area);
		left = read_pixel(1, 1);
		lvgl_unlock();
		zassert_equal(visible, cases[i].visible_after, "Step %d", (int)i);
		zassert_equal(area.x1, 0);
		zassert_equal(area.y1, 0);
		zassert_equal(left == bar, visible, "Step %d: %x", (int)i, left);
	}
	zassert_equal(atomic_get(&warnings), 0);
}

ZTEST_SUITE(reins_status_bar_display, NULL, NULL, before, NULL, NULL);
