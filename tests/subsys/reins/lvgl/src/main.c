/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>

#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log_backend.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/sys/cbprintf.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_mem.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

#include "widget_memory.h"

/**
 * @defgroup bridle_reins_lvgl_tests Reins LVGL Backend Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Longer than LVGL needs to read the input devices and to draw */
#define SETTLE K_MSEC(150)

#define WARM_UP_CHANGES 10
#define PAGE_CHANGES    100

static const struct device *const display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
static const struct device *const touch = DEVICE_DT_GET(DT_CHOSEN(zephyr_touch));

/* The page that has opened last, and its container */
static const struct reins_page *current;
static lv_obj_t *current_container;
static lv_obj_t *button;

/* Created by "bench/hungry" */
static int widgets;

/* The number of warnings in the log, and the text of the last one */
static atomic_t warnings;
static char last_warning[128];

/*
 * Log backend that counts the warnings and keeps the text of the last one
 */

struct text {
	char *buffer;
	size_t size;
	size_t used;
};

static int add_character(int c, void *ctx)
{
	struct text *text = ctx;

	if (text->used < text->size - 1) {
		text->buffer[text->used++] = c;
	}

	return c;
}

static void count_process(const struct log_backend *const backend, union log_msg_generic *msg)
{
	struct text text = {.buffer = last_warning, .size = sizeof(last_warning)};
	size_t length;

	ARG_UNUSED(backend);

	if (log_msg_get_level(&msg->log) != LOG_LEVEL_WRN) {
		return;
	}

	cbpprintf(add_character, &text, log_msg_get_package(&msg->log, &length));
	last_warning[text.used] = '\0';
	atomic_inc(&warnings);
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
 * Test app: a button on the first page opens the second one, which has a button
 * to go back.
 */

REINS_TEXT_DEFINE(bench_title, "Bench");

static void open_clicked(lv_event_t *event)
{
	ARG_UNUSED(event);

	reins_open("bench/second", NULL, 0);
}

static void back_clicked(lv_event_t *event)
{
	ARG_UNUSED(event);

	reins_back();
}

static void add_button(struct reins_page_context *ctx, const char *text, lv_event_cb_t clicked)
{
	lv_obj_t *label;

	current = ctx->page;
	current_container = reins_lvgl_container(ctx);

	button = lv_button_create(current_container);
	lv_obj_center(button);
	lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, NULL);

	label = lv_label_create(button);
	lv_label_set_text(label, text);
}

static int first_open(struct reins_page_context *ctx)
{
	add_button(ctx, "Open", open_clicked);

	return 0;
}

static int second_open(struct reins_page_context *ctx)
{
	lv_obj_t *slider;

	add_button(ctx, "Back", back_clicked);
	slider = lv_slider_create(current_container);
	lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, 0, -20);

	return 0;
}

/* LVGL keeps a list of all labels, which must not be mistaken for a leak. */
static int labels_open(struct reins_page_context *ctx)
{
	add_button(ctx, "Back", back_clicked);
	for (int i = 0; i < 13; i++) {
		lv_label_create(current_container);
	}

	return 0;
}

/*
 * The heap rounds up, and Reins reports the result. These two sizes fill their blocks, so the
 * report shows the same number.
 */
#define LEAK_SIZE (IS_ENABLED(CONFIG_64BIT) ? 64 : 60)

/* Forgets to release this */
static int leaky_open(struct reins_page_context *ctx)
{
	add_button(ctx, "Leaky", back_clicked);

	return lv_malloc(LEAK_SIZE) != NULL ? 0 : -ENOMEM;
}

/* Creates a widget before it fails */
static int broken_open(struct reins_page_context *ctx)
{
	lv_label_create(reins_lvgl_container(ctx));

	return -EIO;
}

/* Creates widgets until there is no memory left */
static int hungry_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);

	while (lv_obj_create(container) != NULL) {
		widgets++;
	}

	return -ENOMEM;
}

/* Needs no widget memory besides the container */
static int empty_open(struct reins_page_context *ctx)
{
	current = ctx->page;
	current_container = reins_lvgl_container(ctx);

	return 0;
}

/* Does not fit into the page pool together with another page of this size */
struct large_state {
	uint8_t data[CONFIG_REINS_PAGE_POOL_SIZE];
};

REINS_APP_DEFINE(bench, &bench_title, "first", struct reins_no_state);
REINS_PAGE_DEFINE(bench, first, &bench_title, struct reins_no_state, .open = first_open);
REINS_PAGE_DEFINE(bench, second, &bench_title, struct reins_no_state, .open = second_open);
REINS_PAGE_DEFINE(bench, large, &bench_title, struct large_state, .open = second_open);
REINS_PAGE_DEFINE(bench, labels, &bench_title, struct reins_no_state, .open = labels_open);
REINS_PAGE_DEFINE(bench, leaky, &bench_title, struct reins_no_state, .open = leaky_open);
REINS_PAGE_DEFINE(bench, broken, &bench_title, struct reins_no_state, .open = broken_open);
REINS_PAGE_DEFINE(bench, hungry, &bench_title, struct reins_no_state, .open = hungry_open);
REINS_PAGE_DEFINE(bench, empty, &bench_title, struct reins_no_state, .open = empty_open);

/*
 * Helpers
 */

/* Wait for the page change, but not until it is drawn. */
static void sync(void)
{
	k_work_queue_drain(lvgl_get_workqueue(), false);
}

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	sync();
}

static void go_back(void)
{
	zassert_ok(reins_back());
	sync();
}

static void assert_visible(const char *name)
{
	zassert_equal_ptr(current, reins_page_find(name), "%s/%s is open instead of %s",
			  current->app->name, current->name, name);
}

static void change_pages(int count)
{
	for (int i = 0; i < count / 2; i++) {
		open_page("bench/second");
		go_back();
	}
}

static size_t used(void)
{
	struct sys_memory_stats stats;

	zassert_ok(lvgl_heap_stats(&stats));

	return stats.allocated_bytes;
}

static void tap_button(void)
{
	lv_area_t area;

	lvgl_lock();
	lv_obj_update_layout(button);
	lv_obj_get_coords(button, &area);
	lvgl_unlock();

	input_report_abs(touch, INPUT_ABS_X, (area.x1 + area.x2) / 2, false, K_FOREVER);
	input_report_abs(touch, INPUT_ABS_Y, (area.y1 + area.y2) / 2, false, K_FOREVER);
	input_report_key(touch, INPUT_BTN_TOUCH, 1, true, K_FOREVER);
	k_sleep(SETTLE);
	input_report_key(touch, INPUT_BTN_TOUCH, 0, true, K_FOREVER);
	k_sleep(SETTLE);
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

	zassert_ok(display_read(display, x, y, &desc, &pixel));

	return pixel;
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	zassert_ok(reins_home());
	sync();
	k_sleep(SETTLE);
	assert_visible("bench/first");
	atomic_clear(&warnings);
}

/**
 * @brief Verify that an open page is on the display, in the colors of the theme.
 *
 * @details
 * The test reads single pixels back from the simulated display. So it covers the
 * whole way from the page over the theme and LVGL to the display driver.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn. It has one
 *   button in the middle.
 *
 * Act:
 * - Read a pixel in the upper left and in the lower right corner.
 * - Read a pixel inside the button, next to its left edge.
 *
 * Assert:
 * - Both corners have the background color of the theme.
 * - The button has the primary color of the theme.
 *
 * @see reins_lvgl_color()
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_pixels)
{
	uint16_t background = lv_color_to_u16(reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND));
	uint16_t primary = lv_color_to_u16(reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY));
	lv_area_t area;

	lvgl_lock();
	lv_obj_get_coords(button, &area);
	lvgl_unlock();

	zassert_equal(read_pixel(0, 0), background);
	zassert_equal(read_pixel(319, 239), background);
	zassert_equal(read_pixel(area.x1 + 4, (area.y1 + area.y2) / 2), primary);
}

/**
 * @brief Verify that the container of a page fills the display, and that only one
 * container is left after a page change.
 *
 * @details
 * During a page change there are two containers, because the new page opens before
 * the old one closes. All containers are children of the active screen.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn.
 *
 * Act:
 * - Open "bench/second".
 *
 * Assert:
 * - The container is as large as the display, 320 x 240 pixels.
 * - The container is visible.
 * - The active screen has exactly one child.
 *
 * @see reins_lvgl_container()
 * @see reins_open()
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_container)
{
	open_page("bench/second");

	lvgl_lock();
	lv_obj_update_layout(current_container);
	zassert_equal(lv_obj_get_width(current_container), 320);
	zassert_equal(lv_obj_get_height(current_container), 240);
	zassert_false(lv_obj_is_hidden(current_container));
	zassert_equal(lv_obj_get_child_count(lv_screen_active()), 1);
	lvgl_unlock();
}

/**
 * @brief Verify that an app can be used with touch only.
 *
 * @details
 * The test reports input events of the touch panel, and does not call the navigation
 * functions itself. The button on each page does that.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn.
 *
 * Act:
 * - Tap the button on the first page.
 * - Tap the button on the page that is open then.
 *
 * Assert:
 * - After the first tap, "bench/second" is open.
 * - After the second tap, "bench/first" is open again.
 *
 * @see reins_open()
 * @see reins_back()
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_touch)
{
	tap_button();
	assert_visible("bench/second");

	tap_button();
	assert_visible("bench/first");
}

/**
 * @brief Verify that a page change waits while another thread holds the lock of LVGL.
 *
 * @details
 * The timer handler of LVGL takes the same lock on the UI thread. It is off during this test.
 * Otherwise it could keep the UI thread waiting, and Reins would not even get to its own lock.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn.
 * - The timer handler of LVGL is off, and the thread of the test holds the lock.
 *
 * Act:
 * - Open "bench/second", and give the UI thread time to work.
 * - Release the lock.
 *
 * Assert:
 * - "bench/first" stays open until the lock is released, and its container is visible.
 * - Then "bench/second" is open.
 *
 * @see reins_open()
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_lock)
{
	const struct reins_page *page;
	bool hidden;

	lvgl_timer_handler_pause();
	sync();

	lvgl_lock();
	zassert_ok(reins_open("bench/second", NULL, 0));
	k_sleep(SETTLE);
	page = current;
	hidden = lv_obj_is_hidden(current_container);
	lvgl_unlock();
	sync();
	lvgl_timer_handler_resume();

	zassert_equal_ptr(page, reins_page_find("bench/first"), "The page change did not wait");
	zassert_false(hidden);
	assert_visible("bench/second");
}

/**
 * @brief Verify that widget memory is back at its starting level after 100 page changes.
 *
 * @details
 * LVGL keeps spare memory in its lists, and an earlier test can have enlarged them.
 * LVGL releases some of it only when it draws. So the test first changes pages until
 * the level is stable, and waits for LVGL before it measures.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn.
 * - Change pages 10 times, wait until LVGL has drawn, and measure the memory in
 *   use.
 *
 * Act:
 * - Open "bench/second" and go back, 50 times.
 * - Wait until LVGL has drawn, and measure again.
 *
 * Assert:
 * - "bench/first" is open.
 * - Exactly as much memory is in use as before.
 * - There is no warning in the log.
 *
 * @see reins_open()
 * @see reins_back()
 * @see reins_lvgl_container()
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_memory)
{
	size_t start;

	/*
	 * An earlier test can leave spare memory in the lists of LVGL. After a
	 * few rounds, every further round has to end with the same amount. LVGL
	 * releases some of it only when it draws, so wait for that both times.
	 */
	change_pages(WARM_UP_CHANGES);
	k_sleep(SETTLE);
	start = used();

	change_pages(PAGE_CHANGES);
	k_sleep(SETTLE);

	assert_visible("bench/first");
	zassert_equal(used(), start, "%zu bytes instead of %zu", used(), start);
	zassert_equal(atomic_get(&warnings), 0);
}

/**
 * @brief Verify that the memory check has no false alarm if the old page closes before the
 * new one opens.
 *
 * @details
 * The state of "bench/large" fills the page pool. If the next page does not fit in
 * together with it, there is a moment without any container.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn.
 * - The number of warnings is 0.
 *
 * Act:
 * - Open "bench/large", then "bench/second", then go to the home page.
 *   Do this three times.
 *
 * Assert:
 * - There is no warning in the log.
 *
 * @see reins_open()
 * @see reins_home()
 * @see CONFIG_REINS_BACKEND_LVGL_MEMORY_CHECK
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_memory_old_page_first)
{
	for (int i = 0; i < 3; i++) {
		open_page("bench/large");
		k_sleep(SETTLE);
		open_page("bench/second");
		k_sleep(SETTLE);
		zassert_ok(reins_home());
		k_sleep(SETTLE);
	}

	zassert_equal(atomic_get(&warnings), 0);
}

/**
 * @brief Verify that the memory check has no false alarm for pages with many labels.
 *
 * @details
 * LVGL keeps a list with all labels of a display and does not release all of its
 * memory when they are deleted. This must not count as memory of the page.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn.
 * - The number of warnings is 0.
 *
 * Act:
 * - Change between "bench/labels" with 14 labels and pages with only one, in
 *   different orders, with and without time to draw in between.
 *
 * Assert:
 * - There is no warning in the log.
 *
 * @see reins_open()
 * @see reins_back()
 * @see reins_home()
 * @see CONFIG_REINS_BACKEND_LVGL_MEMORY_CHECK
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_memory_labels)
{
	open_page("bench/labels");
	k_sleep(SETTLE);
	open_page("bench/second");
	go_back();
	open_page("bench/large");
	open_page("bench/labels");
	k_sleep(SETTLE);
	zassert_ok(reins_home());
	sync();
	open_page("bench/second");
	k_sleep(SETTLE);
	go_back();

	zassert_equal(atomic_get(&warnings), 0);
}

/**
 * @brief Verify that a page that leaves widget memory behind causes one warning with the
 * right size, and that the next page is not blamed for it.
 *
 * @details
 * The page "bench/leaky" allocates LEAK_SIZE bytes with lv_malloc() when it opens, and never
 * releases them.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn.
 * - The number of warnings is 0.
 *
 * Act:
 * - Open the leaky page and go back.
 * - Open the leaky page again, then "bench/large". They do not fit into the page pool
 *   together, so the leaky page closes first.
 * - Open "bench/second" and go back.
 *
 * Assert:
 * - There is no warning while the leaky page is open.
 * - There is one warning after going back, and a second one after "bench/large" has
 *   opened. Both name the leaky page and LEAK_SIZE bytes.
 * - "bench/second" causes no further warning.
 *
 * @see reins_open()
 * @see reins_back()
 * @see CONFIG_REINS_BACKEND_LVGL_MEMORY_CHECK
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_leak)
{
	char expected[sizeof(last_warning)];

	snprintf(expected, sizeof(expected),
		 "Page bench/leaky has left %d bytes of widget memory behind", LEAK_SIZE);

	open_page("bench/leaky");
	zassert_equal(atomic_get(&warnings), 0);
	go_back();
	zassert_equal(atomic_get(&warnings), 1);
	zassert_str_equal(last_warning, expected);

	/* The same if the old page closes first */
	open_page("bench/leaky");
	last_warning[0] = '\0';
	open_page("bench/large");
	zassert_equal(atomic_get(&warnings), 2);
	zassert_str_equal(last_warning, expected);

	/* The next page is not blamed for it. */
	open_page("bench/second");
	go_back();
	zassert_equal(atomic_get(&warnings), 2);
}

/**
 * @brief Verify that the old page stays if the new one does not open, and that nothing is
 * left of the new one.
 *
 * @details
 * The page "bench/broken" creates a label and then returns -EIO.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn.
 * - Measure the widget memory in use.
 *
 * Act:
 * - Open "bench/broken".
 *
 * Assert:
 * - The container of the home page is still visible.
 * - The active screen has exactly one child.
 * - Exactly as much memory is in use as before.
 * - There is no warning in the log.
 *
 * @see reins_open()
 * @see reins_page::open
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_open_fails)
{
	lv_obj_t *container = current_container;
	size_t start = used();

	open_page("bench/broken");

	lvgl_lock();
	zassert_false(lv_obj_is_hidden(container));
	zassert_equal(lv_obj_get_child_count(lv_screen_active()), 1);
	lvgl_unlock();
	zassert_equal(used(), start);
	zassert_equal(atomic_get(&warnings), 0);
}

/**
 * @brief Verify that the old page stays if the new one runs out of widget memory,
 * and that the app can still be used after that.
 *
 * @details
 * The page "bench/hungry" creates widgets until LVGL returns NULL, and then returns
 * -ENOMEM.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn.
 * - Measure the widget memory in use.
 *
 * Act:
 * - Open "bench/hungry".
 * - Open "bench/second".
 *
 * Assert:
 * - "bench/hungry" has created at least one widget.
 * - The container of the home page is still visible, and the active screen has
 *   exactly one child.
 * - Exactly as much memory is in use as before.
 * - There is no warning in the log.
 * - "bench/second" opens.
 *
 * @see reins_open()
 * @see reins_page::open
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_out_of_memory)
{
	lv_obj_t *container = current_container;
	size_t start = used();

	widgets = 0;
	open_page("bench/hungry");

	zassert_true(widgets > 0);
	lvgl_lock();
	zassert_false(lv_obj_is_hidden(container));
	zassert_equal(lv_obj_get_child_count(lv_screen_active()), 1);
	lvgl_unlock();
	zassert_equal(used(), start, "%zu bytes instead of %zu", used(), start);
	zassert_equal(atomic_get(&warnings), 0);

	open_page("bench/second");
	assert_visible("bench/second");
}

/**
 * @brief Verify that a page opens completely, however little widget memory is left.
 *
 * @details
 * LVGL does not check all of its allocations. A container that only gets a part of its
 * memory would have the wrong size, or LVGL would crash.
 *
 * Arrange:
 * - The home page "bench/first" is open.
 * - Use up the widget memory, except for one block. The next round leaves a larger one.
 *
 * Act:
 * - Open "bench/empty".
 *
 * Assert:
 * - It opens every time. If there is no memory for two pages, the old one closes first.
 * - Its container is as wide as the display and ends at the bottom.
 *
 * @see reins_open()
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_little_memory_for_container)
{
	for (size_t size = 0; size <= 2048; size += 16) {
		lv_area_t area;

		lvgl_lock();
		widget_memory_leave(size);
		lvgl_unlock();
		open_page("bench/empty");
		lvgl_lock();
		widget_memory_release();
		lv_obj_update_layout(current_container);
		lv_obj_get_coords(current_container, &area);
		lvgl_unlock();

		assert_visible("bench/empty");
		zassert_equal(area.x1, 0, "%zu bytes: starts at %d", size, (int)area.x1);
		zassert_equal(area.x2, lv_display_get_horizontal_resolution(NULL) - 1);
		zassert_equal(area.y2, lv_display_get_vertical_resolution(NULL) - 1,
			      "%zu bytes: ends at %d", size, (int)area.y2);

		zassert_ok(reins_home());
		sync();
	}
}

ZTEST_SUITE(reins_lvgl, NULL, NULL, before, NULL, NULL);
