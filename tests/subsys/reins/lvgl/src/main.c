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
#include <bridle/reins/backends/lvgl_theme.h>
#include <bridle/reins/buckles/list.h>
#include <bridle/reins/reins.h>
#include <reins_icons.h>

#include "reins_lvgl_internal.h"
#include "widget_memory.h"

/**
 * @defgroup bridle_reins_lvgl_tests Reins LVGL Backend Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Longer than LVGL needs to read the input devices and to draw */
#define SETTLE K_MSEC(150)

/* A page change with its transition, and a bit more */
#ifdef CONFIG_REINS_TRANSITION_DURATION
#define TRANSITION K_MSEC(CONFIG_REINS_TRANSITION_DURATION + 10)
#else
#define TRANSITION K_NO_WAIT
#endif

#define WARM_UP_CHANGES 10
#define PAGE_CHANGES    100

static const struct device *const display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
static const struct device *const touch = DEVICE_DT_GET(DT_CHOSEN(zephyr_touch));
static const struct device *const keys = DEVICE_DT_GET(DT_NODELABEL(reins_sim_keys));

/* The page that has opened last, and its container */
static const struct reins_page *current;
static lv_obj_t *current_container;
static lv_obj_t *button;

/* On "bench/second" */
static lv_obj_t *slider;

/* What all buttons have received */
static int clicks;
static int long_presses;

/* Actions that "bench/second" has received */
static int second_actions;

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

	clicks++;
	reins_open("bench/second", NULL, 0);
}

static void back_clicked(lv_event_t *event)
{
	ARG_UNUSED(event);

	clicks++;
	reins_back();
}

static void long_pressed(lv_event_t *event)
{
	ARG_UNUSED(event);

	long_presses++;
}

static void add_button(struct reins_page_context *ctx, const char *text, lv_event_cb_t clicked)
{
	lv_obj_t *label;

	current = ctx->page;
	current_container = reins_lvgl_container(ctx);

	button = lv_button_create(current_container);
	lv_obj_center(button);
	lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, NULL);
	lv_obj_add_event_cb(button, long_pressed, LV_EVENT_LONG_PRESSED, NULL);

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
	add_button(ctx, "Back", back_clicked);
	slider = lv_slider_create(current_container);
	lv_obj_align(slider, LV_ALIGN_BOTTOM_MID, 0, -20);

	return 0;
}

static bool second_action(struct reins_page_context *ctx, reins_action_t action)
{
	ARG_UNUSED(ctx);
	ARG_UNUSED(action);

	second_actions++;

	return false;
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
#define LONG_TITLE "The temperature of the oven in the bakery at the market"
#define BAR_TOP    10
#define BAR_WIDTH  200

/* Of "bench/motion" */
static lv_obj_t *long_rows[2];
static lv_obj_t *glide_bar;

REINS_TEXT_DEFINE(bench_long_title, LONG_TITLE);
REINS_TEXT_DEFINE(bench_other_title, "Another title that does not fit into its row either");

static bool add_long_rows(lv_obj_t *list)
{
	ARRAY_FOR_EACH(long_rows, i) {
		long_rows[i] =
			buckle_list_add(list, &(const struct buckle_row){.title = LONG_TITLE});
		if (long_rows[i] == NULL) {
			return false;
		}
	}

	return true;
}

/* Two rows with long titles, and a bar at the top left that has a value from the start */
static int motion_open(struct reins_page_context *ctx)
{
	lv_obj_t *list;

	current = ctx->page;
	current_container = reins_lvgl_container(ctx);

	glide_bar = lv_bar_create(current_container);
	lv_obj_set_pos(glide_bar, 0, BAR_TOP);
	lv_obj_set_size(glide_bar, BAR_WIDTH, 10);
	lv_obj_set_style_radius(glide_bar, 0, LV_PART_MAIN);
	lv_obj_set_style_radius(glide_bar, 0, LV_PART_INDICATOR);
	lv_bar_set_value(glide_bar, 20, LV_ANIM_OFF);

	list = buckle_list_create(current_container, NULL);
	lv_obj_set_y(list, 40);
	lv_obj_set_height(list, 150);

	return add_long_rows(list) ? 0 : -ENOMEM;
}

static int hungry_open(struct reins_page_context *ctx)
{
	lv_obj_t *container = reins_lvgl_container(ctx);

	while (lv_obj_create(container) != NULL) {
		widgets++;
	}

	return -ENOMEM;
}

/* Creates a widget again and again while it is open */
struct busy_state {
	lv_obj_t *container;
	lv_timer_t *timer;
};

static void create_label(lv_timer_t *timer)
{
	struct busy_state *busy = lv_timer_get_user_data(timer);

	lv_label_create(busy->container);
}

static int busy_open(struct reins_page_context *ctx)
{
	struct busy_state *busy = ctx->state;

	add_button(ctx, "Back", back_clicked);
	busy->container = current_container;
	busy->timer = lv_timer_create(create_label, 20, busy);

	return busy->timer != NULL ? 0 : -ENOMEM;
}

static void busy_close(struct reins_page_context *ctx)
{
	struct busy_state *busy = ctx->state;

	lv_timer_delete(busy->timer);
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

/* The groups of a button before the page has opened its dialog, and of one after it */
static lv_group_t *asks_groups[2];
static int asks_id;

static int asks_open(struct reins_page_context *ctx)
{
	static const struct reins_dialog dialog = {.title = "Welcome"};

	add_button(ctx, "Before", back_clicked);
	asks_groups[0] = lv_obj_get_group(button);
	asks_id = reins_dialog_open(ctx, &dialog);
	add_button(ctx, "After", back_clicked);
	asks_groups[1] = lv_obj_get_group(button);

	return 0;
}

REINS_APP_DEFINE(bench, &bench_title, "first", struct reins_no_state);
REINS_PAGE_DEFINE(bench, first, &bench_title, struct reins_no_state, .open = first_open);
REINS_PAGE_DEFINE(bench, second, &bench_title, struct reins_no_state, .open = second_open,
		  .action = second_action);
REINS_PAGE_DEFINE(bench, busy, &bench_title, struct busy_state, .open = busy_open,
		  .close = busy_close);
REINS_PAGE_DEFINE(bench, asks, &bench_title, struct reins_no_state, .open = asks_open);
REINS_PAGE_DEFINE(bench, large, &bench_title, struct large_state, .open = second_open);
REINS_PAGE_DEFINE(bench, labels, &bench_title, struct reins_no_state, .open = labels_open);
REINS_PAGE_DEFINE(bench, leaky, &bench_title, struct reins_no_state, .open = leaky_open);
REINS_PAGE_DEFINE(bench, broken, &bench_title, struct reins_no_state, .open = broken_open);
REINS_PAGE_DEFINE(bench, hungry, &bench_title, struct reins_no_state, .open = hungry_open);
REINS_PAGE_DEFINE(bench, motion, &bench_title, struct reins_no_state, .open = motion_open);
REINS_PAGE_DEFINE(bench, empty, &bench_title, struct reins_no_state, .open = empty_open);

/*
 * Helpers
 */

/* Wait for the page change, but not for its transition, and not until the page is drawn. */
static void sync_start(void)
{
	k_work_queue_drain(lvgl_get_workqueue(), false);
}

/* Wait for the page change and its transition. */
static void sync(void)
{
	sync_start();
	k_sleep(TRANSITION);
	sync_start();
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

/* All buttons are in the middle of their page. */
static void press_button(void)
{
	input_report_abs(touch, INPUT_ABS_X, 160, false, K_FOREVER);
	input_report_abs(touch, INPUT_ABS_Y, 120, false, K_FOREVER);
	input_report_key(touch, INPUT_BTN_TOUCH, 1, true, K_FOREVER);
}

static void release_button(void)
{
	input_report_key(touch, INPUT_BTN_TOUCH, 0, true, K_FOREVER);
}

static void tap_button(void)
{
	press_button();
	k_sleep(SETTLE);
	release_button();
	k_sleep(SETTLE);
	sync();
}

static void key(uint16_t code)
{
	zassert_ok(input_report_key(keys, code, 1, true, K_FOREVER));
	zassert_ok(input_report_key(keys, code, 0, true, K_FOREVER));
}

static bool has_state(lv_obj_t *obj, lv_state_t state)
{
	bool result;

	lvgl_lock();
	result = lv_obj_has_state(obj, state);
	lvgl_unlock();

	return result;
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
 * - With little memory, there is no transition, so the old page is gone at once. This needs less
 *   memory, because LVGL does not draw while both pages are open.
 * - If there is a transition, the memory is enough for it.
 *
 * @see reins_open()
 * @see CONFIG_REINS_TRANSITION_SLIDE
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_little_memory_for_container)
{
	int transitions = 0;

	for (size_t size = 0; size <= 8192; size += size < 2048 ? 16 : 128) {
		uint32_t containers;
		lv_area_t area;

		lvgl_lock();
		widget_memory_leave(size);
		lvgl_unlock();
		zassert_ok(reins_open("bench/empty", NULL, 0));
		sync_start();
		lvgl_lock();
		containers = lv_obj_get_child_count(lv_screen_active());
		lvgl_unlock();
		if (containers == 2) {
			transitions++;
			sync();
		}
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

		zassert_equal(containers, transitions > 0 ? 2 : 1, "%zu bytes", size);
		zassert_ok(reins_home());
		sync();
	}

	zassert_equal(transitions > 0, !IS_ENABLED(CONFIG_REINS_TRANSITION_NONE));
}

/*
 * Transition
 */

/* What the display shows at one moment */
struct picture {
	int32_t old_x;
	int32_t new_x;
	/* Next to the left edge of a button in the middle, and at the lower edge */
	uint16_t button;
	bool bottom_is_empty;
	uint32_t containers;
};

static int32_t left_edge(const lv_obj_t *obj)
{
	lv_area_t area;

	lv_obj_get_coords(obj, &area);

	return area.x1;
}

static struct picture take_picture(lv_obj_t *old, lv_obj_t *new)
{
	uint16_t background = lv_color_to_u16(reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND));
	struct picture picture = {.old_x = -1};

	lvgl_lock();
	/* This also moves the pages to their place at this time. */
	lv_refr_now(NULL);
	picture.containers = lv_obj_get_child_count(lv_screen_active());
	if (picture.containers == 2) {
		picture.old_x = left_edge(old);
	}
	picture.new_x = left_edge(new);
	picture.button = read_pixel(130, 120);
	picture.bottom_is_empty = true;
	for (uint16_t y = 225; y < 240; y++) {
		picture.bottom_is_empty &= read_pixel(40, y) == background;
	}
	lvgl_unlock();

	return picture;
}

/* Skip a test if this image changes pages at once. */
static void need_transition(void)
{
	if (IS_ENABLED(CONFIG_REINS_TRANSITION_NONE)) {
		ztest_test_skip();
	}
}

/**
 * @brief Verify that a new page moves in over the old one, and moves out again on the way back.
 *
 * @details
 * "bench/first" has a button in the middle, and "bench/empty" has nothing, not even a background.
 * The button must not be visible through it.
 *
 * Arrange:
 * - The home page "bench/first" is open and drawn.
 *
 * Act:
 * - Open "bench/empty", and look at the display every 20 ms. Go back, and do the same.
 *
 * Assert:
 * - On the way forward, the old page keeps its place. The new page is further to the left each
 *   time, until it is at the left edge.
 * - On the way back, the new page keeps its place, and the old one moves to the right.
 * - The button is only visible where "bench/empty" does not cover it. Both cases occur.
 * - Nothing is visible at the lower edge, for example a scrollbar of the screen.
 * - At the end, only the new page is left.
 *
 * @see CONFIG_REINS_TRANSITION_SLIDE
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_slide)
{
	uint16_t background = lv_color_to_u16(reins_lvgl_color(REINS_LVGL_COLOR_BACKGROUND));
	uint16_t primary = lv_color_to_u16(reins_lvgl_color(REINS_LVGL_COLOR_PRIMARY));

	need_transition();

	for (int forward = 1; forward >= 0; forward--) {
		lv_obj_t *old = current_container;
		int32_t last = forward ? 320 : 0;
		int covered = 0;
		int visible = 0;
		struct picture picture;

		zassert_ok(forward ? reins_open("bench/empty", NULL, 0) : reins_back());
		k_sleep(K_MSEC(10));
		while (true) {
			int32_t x;

			picture = take_picture(old, current_container);
			if (picture.containers == 1) {
				break;
			}

			x = forward ? picture.new_x : picture.old_x;
			zassert_equal(forward ? picture.old_x : picture.new_x, 0);
			zassert_true(forward ? x <= last : x >= last, "%d after %d", x, last);
			zassert_true(IN_RANGE(x, 0, 320));
			last = x;
			if (x <= 130) {
				zassert_equal(picture.button, background, "Visible at %d", x);
				covered++;
			} else {
				zassert_equal(picture.button, primary, "Hidden at %d", x);
				visible++;
			}
			zassert_true(picture.bottom_is_empty);
			k_sleep(K_MSEC(20));
		}

		zassert_true(covered > 0 && visible > 0, "%d, %d", covered, visible);
		zassert_equal(picture.new_x, 0);
		zassert_equal(picture.button, forward ? background : primary);
	}
}

/**
 * @brief Verify that touch has no effect while a page change is running.
 *
 * @details
 * The buttons of "bench/first" and "bench/second" are at the same place.
 *
 * Act:
 * - Open "bench/second", and tap in the middle of the display during the transition. At its start,
 *   the old button is there, and later the new one.
 * - Open it again, touch the display during the transition, and release it 800 ms later.
 * - Open it again with a finger on the button of "bench/first", and release it later.
 * - Do the same, but release it during the transition.
 * - Tap during the transition while LVGL does not run its timers.
 *
 * Assert:
 * - "bench/second" stays open each time, and no button gets a click or a long press.
 * - After that, a tap on its button goes back.
 *
 * @see CONFIG_REINS_TRANSITION_SLIDE
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_slide_touch)
{
	static const struct {
		const char *name;
		/* In milliseconds, the page change starts at 0 */
		int press;
		int release;
		bool paused;
	} cases[] = {
		{"tap on the old page", 10, 60, false}, {"tap on the new page", 120, 180, false},
		{"release later", 120, 1000, false},    {"press before", -100, 1000, false},
		{"only release", -100, 100, false},     {"timers paused", 120, 180, true},
	};

	need_transition();

	ARRAY_FOR_EACH_PTR(cases, c) {
		clicks = 0;
		long_presses = 0;
		if (c->press < 0) {
			press_button();
			k_sleep(K_MSEC(-c->press));
		}
		if (c->paused) {
			lvgl_timer_handler_pause();
		}
		zassert_ok(reins_open("bench/second", NULL, 0));
		if (c->press > 0) {
			k_sleep(K_MSEC(c->press));
			press_button();
		}
		k_sleep(K_MSEC(c->release - MAX(c->press, 0)));
		release_button();
		k_sleep(K_MSEC(1200 - c->release));
		if (c->paused) {
			/* Otherwise the button can still be without a position, and gets no click.
			 */
			lvgl_lock();
			lv_obj_update_layout(lv_screen_active());
			lvgl_unlock();
			lvgl_timer_handler_resume();
			k_sleep(SETTLE);
		}
		zassert_equal_ptr(current, reins_page_find("bench/second"), "%s", c->name);
		zassert_equal(clicks, 0, "%s", c->name);
		zassert_equal(long_presses, 0, "%s", c->name);

		tap_button();
		zassert_equal_ptr(current, reins_page_find("bench/first"), "%s", c->name);
	}
}

/**
 * @brief Verify that only the new page shows a focus during a transition, and that it gets the
 * actions afterwards.
 *
 * @details
 * Something else than the user opens the page, while the user edits a value.
 *
 * Arrange:
 * - Open "bench/second" with a key, and edit its slider.
 *
 * Act:
 * - Open "bench/first" with an argument, so that it is another page than the home page.
 * - During the transition, look at the focus, and press Esc.
 * - Wait, and look at the focus again.
 *
 * Assert:
 * - During the transition, the slider has no frame any more, and the button of the new page has
 *   one. Nothing happens with the key.
 * - After the transition, the key goes back to "bench/second". The slider has the focus again, and
 *   the user does not edit it.
 * - The old page has not received any action.
 *
 * @see REINS_ACTION_BACK
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_slide_focus)
{
	int arg = 1;
	lv_obj_t *old_slider;
	bool old_focus;
	bool new_focus;

	need_transition();

	/* The first key shows the focus, the others go to the slider and edit it. */
	open_page("bench/second");
	key(INPUT_KEY_DOWN);
	key(INPUT_KEY_DOWN);
	key(INPUT_KEY_ENTER);
	k_sleep(SETTLE);
	zassert_true(has_state(slider, LV_STATE_FOCUS_KEY | LV_STATE_EDITED));
	old_slider = slider;
	second_actions = 0;

	zassert_ok(reins_open("bench/first", &arg, sizeof(arg)));
	k_sleep(K_MSEC(50));
	assert_visible("bench/first");
	lvgl_lock();
	old_focus = lv_obj_has_state(old_slider, LV_STATE_FOCUS_KEY) ||
		    lv_obj_has_state(old_slider, LV_STATE_EDITED);
	new_focus = lv_obj_has_state(button, LV_STATE_FOCUS_KEY);
	lvgl_unlock();
	zassert_false(old_focus, "The old page still has a frame");
	zassert_true(new_focus);

	key(INPUT_KEY_ESC);
	k_sleep(K_MSEC(50));
	assert_visible("bench/first");
	sync();
	sync();
	assert_visible("bench/second");
	zassert_true(has_state(slider, LV_STATE_FOCUS_KEY));
	zassert_false(has_state(slider, LV_STATE_EDITED));
	zassert_equal(second_actions, 0);

	/* The other tests do not expect a focus. */
	tap_button();
}

/**
 * @brief Verify that a page change comes to its end while LVGL does not run its timers.
 *
 * @details
 * A product can pause them while the display is off. The animation then stops.
 *
 * Arrange:
 * - The timer handler of LVGL is off.
 *
 * Act:
 * - Open "bench/empty", wait for the time of the transition, and go back.
 *
 * Assert:
 * - The old page is gone each time, and the new one is at its place.
 *
 * @see CONFIG_REINS_TRANSITION_DURATION
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_slide_timers_paused)
{
	struct picture pictures[2];

	need_transition();

	lvgl_timer_handler_pause();
	open_page("bench/empty");
	pictures[0] = take_picture(NULL, current_container);
	go_back();
	pictures[1] = take_picture(NULL, current_container);
	lvgl_timer_handler_resume();

	ARRAY_FOR_EACH(pictures, i) {
		zassert_equal(pictures[i].containers, 1);
		zassert_equal(pictures[i].new_x, 0);
	}
	assert_visible("bench/first");
}

/**
 * @brief Verify that the memory check has no false alarm if a page changes during a transition.
 *
 * @details
 * "bench/busy" creates a label every 20 ms, so both pages of the page change can need more memory
 * than at its start.
 *
 * Act:
 * - Open "bench/busy" from the home page, and from there "bench/second". Go back twice.
 * - Open "bench/leaky", which leaves memory behind, and go back.
 *
 * Assert:
 * - There is no warning for "bench/busy" and the pages next to it.
 * - The check still works after that, so there is one warning for "bench/leaky".
 *
 * @see CONFIG_REINS_BACKEND_LVGL_MEMORY_CHECK
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_memory_page_changes)
{
	open_page("bench/busy");
	k_sleep(SETTLE);
	open_page("bench/second");
	go_back();
	go_back();
	k_sleep(SETTLE);
	zassert_equal(atomic_get(&warnings), 0, "%s", last_warning);

	open_page("bench/leaky");
	go_back();
	zassert_equal(atomic_get(&warnings), 1);
}

/*
 * Dialogs
 */

#define DIALOG_CYCLES 100

/* What the callbacks of the dialogs have received */
static int dialog_calls;
static int dialog_answer;

static void dialog_answered(int answer, void *user_data)
{
	ARG_UNUSED(user_data);

	dialog_calls++;
	dialog_answer = answer;
}

static const char *const meals[] = {"Bread", "Pizza",  "Cake",     "Roast",    "Fish",
				    "Soup",  "Cookie", "Sausages", "Potatoes", "Toast"};

static const struct reins_dialog message = {
	.kind = REINS_DIALOG_MESSAGE,
	.title = "Oven",
	.text = "The bread is done.",
	.answered = dialog_answered,
};

static const struct reins_dialog question = {
	.kind = REINS_DIALOG_CONFIRM,
	.title = "Stop?",
	.text = "The bread is not done yet.",
	.answered = dialog_answered,
};

static const struct reins_dialog choice = {
	.kind = REINS_DIALOG_CHOICE,
	.title = "What is in the oven?",
	.answers = meals,
	.answer_count = ARRAY_SIZE(meals),
	.answered = dialog_answered,
};

/* Longer than the display is high */
static const struct reins_dialog long_message = {
	.title = "Cleaning",
	.text = "1\n2\n3\n4\n5\n6\n7\n8\n9\n10\n11\n12\n13\n14\n15\n16\n17\n18\n19\n20",
	.answered = dialog_answered,
};

/* Wait until the dialog is visible and drawn, or gone. */
static void dialog_sync(void)
{
	sync_start();
	k_sleep(SETTLE);
	sync_start();
}

static int open_dialog(const struct reins_dialog *dialog)
{
	int id = reins_dialog_open_system(dialog, 0);

	zassert_true(id > 0, "%d", id);
	dialog_sync();

	return id;
}

/* The caller has the lock of LVGL, so the dialog appears after it has released it. */
static int open_dialog_locked(const struct reins_dialog *dialog)
{
	return reins_dialog_open_system(dialog, 0);
}

static void close_dialog(int id)
{
	zassert_ok(reins_dialog_close(id));
	dialog_sync();
}

/* The element of the visible dialog, or NULL */
static lv_obj_t *dialog_element(const char *id)
{
	lv_obj_t *obj;

	lvgl_lock();
	obj = lv_obj_find_by_name(lv_layer_top(), id);
	lvgl_unlock();

	return obj;
}

static lv_area_t area_of(const char *id)
{
	lv_obj_t *obj = dialog_element(id);
	lv_area_t area = {0};

	zassert_not_null(obj, "%s is not visible", id);
	lvgl_lock();
	lv_obj_get_coords(obj, &area);
	lvgl_unlock();

	return area;
}

static void press_at(const lv_area_t *area)
{
	input_report_abs(touch, INPUT_ABS_X, (area->x1 + area->x2) / 2, false, K_FOREVER);
	input_report_abs(touch, INPUT_ABS_Y, (area->y1 + area->y2) / 2, false, K_FOREVER);
	input_report_key(touch, INPUT_BTN_TOUCH, 1, true, K_FOREVER);
	k_sleep(SETTLE);
}

static void release(void)
{
	release_button();
	k_sleep(SETTLE);
	dialog_sync();
}

static void tap(const char *id)
{
	lv_area_t area = area_of(id);

	press_at(&area);
	release();
}

/* Is the focus on this element? */
static bool is_focused(const char *id)
{
	lv_obj_t *obj = dialog_element(id);

	return obj != NULL && has_state(obj, LV_STATE_FOCUS_KEY);
}

static void press_key(uint16_t code)
{
	key(code);
	k_sleep(SETTLE);
	dialog_sync();
}

static void dialog_before(void)
{
	dialog_calls = 0;
	dialog_answer = -100;
	clicks = 0;
}

/**
 * @brief Verify that a touch answers a dialog, and does not reach the page below.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_touch)
{
	/* Outside of the box, on the page */
	const lv_area_t corner = {2, 2, 4, 4};
	int id;

	dialog_before();
	id = open_dialog(&question);
	press_at(&corner);
	release();
	zassert_equal(dialog_calls, 0);
	assert_visible("bench/first");

	tap("dialog-yes");
	zassert_equal(dialog_calls, 1);
	zassert_equal(dialog_answer, REINS_DIALOG_YES);
	zassert_is_null(dialog_element("dialog"));

	open_dialog(&message);
	tap("dialog-ok");
	zassert_equal(dialog_calls, 2);
	zassert_equal(dialog_answer, REINS_DIALOG_OK);
	zassert_equal(clicks, 0, "the page was clicked");
	zassert_equal(reins_dialog_close(id), -ENOENT);
}

/**
 * @brief Verify that a finger which is on the display when a dialog appears or closes does
 * nothing.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_finger)
{
	lv_area_t ok;
	lv_area_t box;
	int id;

	dialog_before();
	id = open_dialog(&message);
	ok = area_of("dialog-ok");
	box = area_of("dialog");
	close_dialog(id);
	dialog_calls = 0;

	/* The finger is where the button appears. */
	press_at(&ok);
	id = open_dialog(&message);
	release();
	zassert_equal(dialog_calls, 0, "the finger has answered");
	tap("dialog-ok");
	zassert_equal(dialog_calls, 1);

	/* The finger is on the dialog, above the button of the page, when the dialog closes. */
	id = open_dialog(&message);
	zassert_true(box.y1 < 120 && box.y2 > 120, "the dialog does not cover the middle");
	press_button();
	k_sleep(SETTLE);
	close_dialog(id);
	release_button();
	k_sleep(SETTLE);
	sync();
	zassert_equal(clicks, 0, "the finger has clicked on the page");
	assert_visible("bench/first");

	/* A touch that LVGL has not read yet when the dialog appears. */
	dialog_calls = 0;
	lvgl_lock();
	input_report_abs(touch, INPUT_ABS_X, (ok.x1 + ok.x2) / 2, false, K_FOREVER);
	input_report_abs(touch, INPUT_ABS_Y, (ok.y1 + ok.y2) / 2, false, K_FOREVER);
	input_report_key(touch, INPUT_BTN_TOUCH, 1, true, K_FOREVER);
	k_sleep(K_MSEC(10));
	id = open_dialog_locked(&message);
	lvgl_unlock();
	k_sleep(SETTLE);
	release();
	zassert_equal(dialog_calls, 0, "a waiting touch has answered");

	/* The same when the dialog closes, above the button of the page. */
	lvgl_lock();
	press_button();
	k_sleep(K_MSEC(10));
	(void)reins_dialog_close(id);
	lvgl_unlock();
	k_sleep(SETTLE);
	release_button();
	k_sleep(SETTLE);
	sync();
	zassert_equal(clicks, 0, "a waiting touch has clicked on the page");
}

/**
 * @brief Verify that keys answer a dialog, that the focus starts on the answer which changes
 * nothing, and that it stays inside the dialog.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_keys)
{
	bool page_focused;

	dialog_before();
	open_dialog(&question);
	/* The first key only shows the focus if the user has touched the display before. */
	press_key(INPUT_KEY_PAGEDOWN);
	if (!is_focused("dialog-no")) {
		press_key(INPUT_KEY_PAGEDOWN);
	}
	zassert_true(is_focused("dialog-yes") || is_focused("dialog-no"));
	for (int i = 0; i < 4; i++) {
		press_key(INPUT_KEY_PAGEDOWN);
		page_focused = has_state(button, LV_STATE_FOCUS_KEY);
		zassert_false(page_focused, "the focus has left the dialog");
		zassert_true(is_focused("dialog-yes") || is_focused("dialog-no"));
	}
	if (is_focused("dialog-no")) {
		press_key(INPUT_KEY_PAGEDOWN);
	}
	press_key(INPUT_KEY_ENTER);
	zassert_equal(dialog_calls, 1);
	zassert_equal(dialog_answer, REINS_DIALOG_YES);

	/* Now the focus is visible from the start. */
	open_dialog(&question);
	zassert_true(is_focused("dialog-no"));
	press_key(INPUT_KEY_ENTER);
	zassert_equal(dialog_answer, REINS_DIALOG_NO);
	/* The page has its focus again. */
	zassert_true(has_state(button, LV_STATE_FOCUS_KEY));

	/* Back and home do not close a system dialog. */
	open_dialog(&choice);
	press_key(INPUT_KEY_ESC);
	press_key(INPUT_KEY_HOME);
	zassert_not_null(dialog_element("dialog"));
	zassert_equal(dialog_calls, 2);
	press_key(INPUT_KEY_DOWN);
	press_key(INPUT_KEY_DOWN);
	press_key(INPUT_KEY_ENTER);
	zassert_equal(dialog_calls, 3);
	zassert_equal(dialog_answer, 2);
}

/**
 * @brief Verify that long texts and long lists of answers stay on the display and scroll.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_long)
{
	lv_area_t box;
	lv_area_t ok;
	lv_area_t before;
	lv_area_t after;

	dialog_before();
	open_dialog(&long_message);
	box = area_of("dialog");
	ok = area_of("dialog-ok");
	zassert_true(box.y1 >= 0 && box.y2 < 240, "%d to %d", box.y1, box.y2);
	zassert_true(ok.y2 < box.y2, "the button is not visible");
	before = area_of("dialog-text");
	zassert_true(before.y1 > box.y1, "the text does not start at the top");
	/* After a touch, the first key only shows the focus. */
	press_key(INPUT_KEY_DOWN);
	press_key(INPUT_KEY_DOWN);
	after = area_of("dialog-text");
	zassert_true(after.y1 < before.y1, "the text does not scroll");
	press_key(INPUT_KEY_ENTER);
	zassert_equal(dialog_calls, 1);

	open_dialog(&choice);
	box = area_of("dialog");
	zassert_true(box.y1 >= 0 && box.y2 < 240, "%d to %d", box.y1, box.y2);
	/* Previous goes from the first answer to the last one. */
	press_key(INPUT_KEY_PAGEUP);
	if (dialog_calls == 1) {
		press_key(INPUT_KEY_ENTER);
	}
	zassert_equal(dialog_calls, 2);
	zassert_equal(dialog_answer, ARRAY_SIZE(meals) - 1, "%d", dialog_answer);
}

static void dialog_cycles(const struct reins_dialog *dialog, int count)
{
	for (int i = 0; i < count; i++) {
		int id = reins_dialog_open_system(dialog, 0);

		zassert_true(id > 0);
		sync_start();
		/* LVGL releases some memory only when it draws. */
		k_sleep(K_MSEC(40));
		zassert_ok(reins_dialog_close(id));
		sync_start();
	}
}

/**
 * @brief Verify that dialogs leave no widget memory behind, and that they do not disturb
 * the memory check of the pages.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_memory)
{
	size_t start;
	size_t end;
	int id;

	dialog_before();
	change_pages(WARM_UP_CHANGES);
	dialog_cycles(&question, WARM_UP_CHANGES);
	dialog_cycles(&choice, WARM_UP_CHANGES);
	k_sleep(SETTLE);
	start = used();
	dialog_cycles(&question, DIALOG_CYCLES / 2);
	dialog_cycles(&choice, DIALOG_CYCLES / 2);
	k_sleep(SETTLE);
	end = used();
	TC_PRINT("Widget memory before and after %d dialogs: %zu and %zu bytes\n", DIALOG_CYCLES,
		 start, end);
	zassert_equal(end, start);

	/* Page changes below a dialog, and a dialog that opens and closes around them */
	id = open_dialog(&choice);
	change_pages(4);
	open_page("bench/second");
	close_dialog(id);
	change_pages(4);
	open_page("bench/first");
	k_sleep(SETTLE);
	id = open_dialog(&message);
	open_page("bench/second");
	close_dialog(id);
	go_back();
	k_sleep(SETTLE);
	change_pages(4);
	k_sleep(SETTLE);
	zassert_equal(atomic_get(&warnings), 0, "%s", last_warning);

	/*
	 * A real leak is still found, also if the page has opened below a dialog which needs
	 * more than the page leaks. A leak stays for the rest of the suite, so there is only one.
	 */
	id = open_dialog(&choice);
	open_page("bench/leaky");
	k_sleep(SETTLE);
	close_dialog(id);
	zassert_ok(reins_home());
	sync();
	k_sleep(SETTLE);
	zassert_equal(atomic_get(&warnings), 1, "the leak is not reported");
	zassert_not_null(strstr(last_warning, "bench/leaky"), "%s", last_warning);
}

/* Does the visible dialog have a shadow? */
static bool has_shadow(void)
{
	lv_obj_t *box = dialog_element("dialog");
	bool result;

	lvgl_lock();
	result = lv_obj_get_style_shadow_width(box, LV_PART_MAIN) > 0;
	lvgl_unlock();

	return result;
}

/**
 * @brief Verify that a dialog never crashes LVGL, whatever memory is left, and that a
 * system dialog appears when memory is free again. If there is not enough memory for the
 * shadow, the dialog appears without it, and the log has one warning.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_little_memory)
{
	static void *blocks[512];
	int shown = 0;
	int waited = 0;
	int plain = 0;

	dialog_before();
	for (size_t keep = 0; keep < 40; keep += 2) {
		size_t count = 0;
		bool visible;
		int id;

		lvgl_lock();
		while (count < ARRAY_SIZE(blocks) && (blocks[count] = lv_malloc(512)) != NULL) {
			count++;
		}
		zassert_true(count < ARRAY_SIZE(blocks));
		for (size_t i = 0; i < keep && count > 0; i++) {
			lv_free(blocks[--count]);
		}
		lvgl_unlock();

		id = reins_dialog_open_system(&question, 0);
		zassert_true(id > 0);
		dialog_sync();
		visible = dialog_element("dialog") != NULL;

		lvgl_lock();
		while (count > 0) {
			lv_free(blocks[--count]);
		}
		lvgl_unlock();

		if (visible) {
			shown++;
			plain += has_shadow() ? 0 : 1;
		} else {
			waited++;
			/* Longer than the time between two tries */
			k_sleep(K_MSEC(600));
			dialog_sync();
			zassert_not_null(dialog_element("dialog"), "the dialog is lost");
		}
		close_dialog(id);
	}
	zassert_true(shown > 0 && waited > 0, "%d shown, %d waited", shown, waited);
	if (IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_SHADOW)) {
		zassert_true(plain > 0 && plain < shown, "%d of %d are plain", plain, shown);
		/* One for each plain dialog, and none for a dialog that waits */
		zassert_equal(atomic_get(&warnings), plain, "%ld warnings, %d plain",
			      atomic_get(&warnings), plain);
	}
	zassert_equal(dialog_calls, 20);
}

/**
 * @brief Verify that a dialog waits for the end of a transition, and that it stays above a
 * page change below it.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_transition)
{
	lv_area_t ok;
	bool during;
	int id;

	need_transition();
	dialog_before();
	zassert_ok(reins_open("bench/second", NULL, 0));
	sync_start();
	id = reins_dialog_open_system(&message, 0);
	zassert_true(id > 0);
	sync_start();
	during = dialog_element("dialog") != NULL;
	sync();
	dialog_sync();
	zassert_false(during, "the dialog has appeared during the transition");
	ok = area_of("dialog-ok");

	/* A touch during the next transition does not answer. */
	zassert_ok(reins_home());
	sync_start();
	zassert_not_null(dialog_element("dialog"));
	press_at(&ok);
	release();
	zassert_equal(dialog_calls, 0, "answered during a transition");
	tap("dialog-ok");
	zassert_equal(dialog_calls, 1);
	assert_visible("bench/first");
}

/**
 * @brief Verify that a page can open a dialog in open(), and create more widgets after that.
 *
 * Keys only reach the widgets of the page if all of them are in its group.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_in_open)
{
	bool visible;

	open_page("bench/asks");
	dialog_sync();
	visible = dialog_element("dialog") != NULL;
	zassert_true(asks_id > 0, "%d", asks_id);
	zassert_true(visible);
	zassert_not_null(asks_groups[0]);
	zassert_equal_ptr(asks_groups[0], asks_groups[1], "the button belongs to another page");
	close_dialog(asks_id);
}

#define DISPLAY_WIDTH  DT_PROP(DT_CHOSEN(zephyr_display), width)
#define DISPLAY_HEIGHT DT_PROP(DT_CHOSEN(zephyr_display), height)

/* The right edge of an object behind the dialog, left of the center of the display */
#define EDGE 100

/* A white object on the page, from the left to EDGE, or NULL */
static lv_obj_t *bright;

/* The page belongs to the test, so it can add something that no page would have. */
static void show_bright(bool show)
{
	lvgl_lock();
	if (show) {
		bright = lv_obj_create(current_container);
		lv_obj_remove_style_all(bright);
		lv_obj_set_size(bright, EDGE, DISPLAY_HEIGHT);
		lv_obj_set_style_bg_opa(bright, LV_OPA_COVER, 0);
		lv_obj_set_style_bg_color(bright, lv_color_white(), 0);
	} else {
		lv_obj_delete(bright);
	}
	lvgl_unlock();
	k_sleep(SETTLE);
}

static int green(uint16_t x, uint16_t y)
{
	return (read_pixel(x, y) >> 5) & BIT_MASK(6);
}

/**
 * @brief Verify that a dialog has exactly the effects that are enabled.
 *
 * @details
 * The test looks at the pixels, because a style alone does not show that LVGL draws it. It runs
 * without effects, with a translucent box, and with all effects.
 *
 * Arrange:
 * - A dialog is open over a page with one color.
 *
 * Act:
 * - Read a pixel below the box, and one far away from it.
 * - Show a white object behind the left part of the dialog. Read a pixel in the box, and two
 *   pixels above the box, on both sides of the edge of the object.
 *
 * Assert:
 * - With the shadow, the page is darker next to the box. Otherwise it has the same color.
 * - With the translucent box, the object changes the color inside of the box.
 * - With the blur, the page has some of the color of the object next to its edge.
 *
 * @see reins_lvgl_theme::dialog
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_effects)
{
	lv_area_t box;
	int next_to_box;
	int far_away;
	int inside[2];
	int next_to_edge;
	int page;
	int id;

	dialog_before();
	open_page("bench/second");
	k_sleep(SETTLE);
	id = open_dialog(&question);
	box = area_of("dialog");

	next_to_box = green(DISPLAY_WIDTH / 2, box.y2 + 3);
	far_away = green(DISPLAY_WIDTH / 2, DISPLAY_HEIGHT - 1);
	inside[0] = green(box.x1 + 5, (box.y1 + box.y2) / 2);
	show_bright(true);
	inside[1] = green(box.x1 + 5, (box.y1 + box.y2) / 2);
	next_to_edge = green(EDGE + 2, 10);
	page = green(DISPLAY_WIDTH - 1, 10);
	show_bright(false);
	close_dialog(id);

	TC_PRINT("Next to the box %d, page %d; box %d and %d; next to the edge %d, page %d\n",
		 next_to_box, far_away, inside[0], inside[1], next_to_edge, page);
	zassert_equal(next_to_box < far_away,
		      IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_SHADOW));
	zassert_equal(inside[1] > inside[0],
		      IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_TRANSLUCENT));
	zassert_equal(next_to_edge > page,
		      IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_BLUR));
}

static void take_shot(uint16_t *pixels)
{
	const struct display_buffer_descriptor desc = {
		.buf_size = DISPLAY_WIDTH * DISPLAY_HEIGHT * sizeof(uint16_t),
		.width = DISPLAY_WIDTH,
		.height = DISPLAY_HEIGHT,
		.pitch = DISPLAY_WIDTH,
	};

	zassert_ok(display_read(display, 0, 0, &desc, pixels));
}

/* The color in the middle of a widget */
static uint16_t color_of(lv_obj_t *obj)
{
	static uint16_t picture[DISPLAY_WIDTH * DISPLAY_HEIGHT];
	lv_area_t area;

	k_sleep(SETTLE);
	lvgl_lock();
	lv_obj_get_coords(obj, &area);
	lvgl_unlock();
	take_shot(picture);

	return picture[(area.y1 + area.y2) / 2 * DISPLAY_WIDTH + (area.x1 + area.x2) / 2];
}

/**
 * @brief Verify that a symbol has the color of the text next to it, and an icon its own.
 *
 * @details
 * Both icons of the test come from the same SVG file, a red square.
 *
 * Arrange:
 * - A page with a parent that has green text, a symbol and an icon in it.
 *
 * Act:
 * - Disable the parent, which then has blue text. The symbol gets no call of its own.
 * - Press the parent, which mixes all its colors with white.
 * - Show the symbol as an icon, and the icon in its large size.
 *
 * Assert:
 * - The symbol is first green, then blue, then the lighter green that a text has. As an icon, it
 *   is red.
 * - The icon is always red.
 * - The widgets have the sizes from Kconfig.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_icon_colors)
{
	const uint16_t red = lv_color_to_u16(lv_color_hex(0xff0000));
	const uint16_t green = lv_color_to_u16(lv_color_hex(0x00ff00));
	const uint16_t blue = lv_color_to_u16(lv_color_hex(0x0000ff));
	const uint16_t light_green =
		lv_color_to_u16(lv_color_mix(lv_color_white(), lv_color_hex(0x00ff00), LV_OPA_50));
	lv_obj_t *parent;
	lv_obj_t *symbol;
	lv_obj_t *icon;

	open_page("bench/empty");
	lvgl_lock();
	parent = lv_obj_create(lv_screen_active());
	zassert_not_null(parent);
	lv_obj_set_size(parent, 200, 100);
	lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_ROW);
	lv_obj_set_style_text_color(parent, lv_color_hex(0x00ff00), 0);
	lv_obj_set_style_text_color(parent, lv_color_hex(0x0000ff), LV_STATE_DISABLED);
	lv_obj_set_style_recolor_opa(parent, LV_OPA_TRANSP, LV_STATE_DISABLED);
	lv_obj_set_style_opa(parent, LV_OPA_COVER, LV_STATE_DISABLED);
	symbol = lv_image_create(parent);
	icon = lv_image_create(parent);
	zassert_not_null(symbol);
	zassert_not_null(icon);
	reins_lvgl_set_icon(symbol, &symbol_red, REINS_ICON_SMALL);
	reins_lvgl_set_icon(icon, &icon_red, REINS_ICON_SMALL);
	lvgl_unlock();

	zassert_equal(color_of(symbol), green);
	zassert_equal(color_of(icon), red);
	zassert_equal(lv_obj_get_width(symbol), CONFIG_REINS_ICON_SMALL);

	lvgl_lock();
	lv_obj_set_disabled(parent, true);
	lvgl_unlock();
	zassert_equal(color_of(symbol), blue);
	zassert_equal(color_of(icon), red);

	lvgl_lock();
	lv_obj_set_disabled(parent, false);
	lv_obj_set_style_recolor(parent, lv_color_white(), LV_STATE_PRESSED);
	lv_obj_set_style_recolor_opa(parent, LV_OPA_50, LV_STATE_PRESSED);
	lv_obj_add_state(parent, LV_STATE_PRESSED);
	lvgl_unlock();
	zassert_equal(color_of(symbol), light_green);
	lvgl_lock();
	lv_obj_remove_state(parent, LV_STATE_PRESSED);
	lvgl_unlock();

	lvgl_lock();
	reins_lvgl_set_icon(symbol, &icon_red, REINS_ICON_SMALL);
	reins_lvgl_set_icon(icon, &icon_red, REINS_ICON_LARGE);
	lvgl_unlock();
	zassert_equal(color_of(symbol), red);
	zassert_equal(color_of(icon), red);
	zassert_equal(lv_obj_get_height(icon), CONFIG_REINS_ICON_LARGE);

	lvgl_lock();
	lv_obj_delete(parent);
	lvgl_unlock();
}

/**
 * @brief Verify that an icon with only one size also works where the other one is asked for.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_icon_other_size)
{
	const struct reins_icon small = {.small = "small"};
	const struct reins_icon large = {.large = "large"};
	const struct reins_icon none = {};

	zassert_equal(reins_lvgl_icon(&small, REINS_ICON_LARGE), small.small);
	zassert_equal(reins_lvgl_icon(&large, REINS_ICON_SMALL), large.large);
	zassert_is_null(reins_lvgl_icon(&none, REINS_ICON_SMALL));
}

/**
 * @brief Verify that a dialog looks right after something behind it has changed.
 *
 * @details
 * LVGL draws only what has changed. But a blur also moves colors to the pixels around, and with
 * a translucent box, the box has to change, too.
 *
 * Arrange:
 * - A dialog is open.
 *
 * Act:
 * - Show a white object on the page behind the dialog, and take a picture.
 * - Draw the whole display again, and take another one.
 *
 * Assert:
 * - Both pictures are the same.
 *
 * @see reins_lvgl_theme::dialog
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_value_behind)
{
	static uint16_t part[DISPLAY_WIDTH * DISPLAY_HEIGHT];
	static uint16_t whole[DISPLAY_WIDTH * DISPLAY_HEIGHT];
	int id;

	dialog_before();
	id = open_dialog(&question);
	show_bright(true);
	take_shot(part);
	lvgl_lock();
	lv_obj_invalidate(lv_screen_active());
	lvgl_unlock();
	k_sleep(SETTLE);
	take_shot(whole);
	show_bright(false);
	close_dialog(id);

	zassert_mem_equal(part, whole, sizeof(whole));
}

/**
 * @brief Verify that the user can read a dialog over the brightest and the darkest page.
 *
 * @details
 * This is how a product checks a theme with translucent dialogs. The test runs with a dimmed
 * page and with one that is not dimmed.
 *
 * Arrange:
 * - No dialog is open.
 *
 * Act:
 * - Check the contrast without a dialog, and with one.
 * - Make the box almost transparent, and check again.
 *
 * Assert:
 * - Without a dialog, the result is -ENOENT.
 * - The dialog of the theme has no color with too little contrast.
 * - The dialog that is almost transparent has some.
 *
 * @see reins_lvgl_check_dialog_contrast()
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_dialog_contrast)
{
	int without;
	int good;
	int weak;
	int id;

	dialog_before();
	without = reins_lvgl_check_dialog_contrast();
	id = open_dialog(&question);
	good = reins_lvgl_check_dialog_contrast();
	lvgl_lock();
	lv_obj_set_style_bg_opa(lv_obj_find_by_name(lv_layer_top(), "dialog"), LV_OPA_10, 0);
	lvgl_unlock();
	weak = reins_lvgl_check_dialog_contrast();
	close_dialog(id);

	zassert_equal(without, -ENOENT);
	zassert_equal(good, 0);
	zassert_true(weak > 0, "%d", weak);
}

#define ROLLS  IS_ENABLED(CONFIG_REINS_LVGL_TEXT_ROLL)
#define GLIDES IS_ENABLED(CONFIG_REINS_LVGL_BAR_GLIDE)

/* A text waits before it starts, and at its end. It moves by 40 pixels in a second. */
#define ROLL_STARTS K_MSEC(1500)
#define ROLL_ENDS   K_SECONDS(25)

static lv_obj_t *title_of(int row)
{
	return lv_obj_get_child(long_rows[row], 0);
}

/* The first key only makes the focus visible. */
static void use_keys(void)
{
	press_key(INPUT_KEY_PAGEDOWN);
}

/* Is the text shortened? */
static bool has_dots(lv_obj_t *label)
{
	const char *text;
	bool result;

	lvgl_lock();
	text = lv_label_get_text(label);
	result = strcmp(text + strlen(text) - 3, "...") == 0;
	lvgl_unlock();

	return result;
}

/* Do the pixels of the label change without any action? */
static bool moves(lv_obj_t *label)
{
	static uint16_t pictures[2][DISPLAY_WIDTH * DISPLAY_HEIGHT];
	lv_area_t area;

	lvgl_lock();
	lv_obj_get_coords(label, &area);
	lvgl_unlock();
	take_shot(pictures[0]);
	k_sleep(K_MSEC(500));
	take_shot(pictures[1]);

	for (int32_t y = MAX(area.y1, 0); y <= MIN(area.y2, DISPLAY_HEIGHT - 1); y++) {
		size_t start = y * DISPLAY_WIDTH + area.x1;

		if (memcmp(&pictures[0][start], &pictures[1][start],
			   lv_area_get_width(&area) * sizeof(uint16_t)) != 0) {
			return true;
		}
	}

	return false;
}

/* Does it move at some time? A text stands still for a while each time that it turns. */
static __maybe_unused bool moves_soon(lv_obj_t *label)
{
	for (int i = 0; i < 4; i++) {
		if (moves(label)) {
			return true;
		}
	}

	return false;
}

static __maybe_unused void set_title(int row, const char *title)
{
	lvgl_lock();
	lv_label_set_text(title_of(row), title);
	lvgl_unlock();
}

/**
 * @brief Verify that only the text of the element with the focus rolls.
 *
 * @details
 * The test runs with and without the option. Without it, long texts always end with dots.
 *
 * Arrange:
 * - The user works with keys. A page with two rows is open, and both titles are too long.
 *
 * Act:
 * - Wait until the text has started. Then move the focus to the second row.
 * - Give the row with the focus another text, and move the focus back.
 *
 * Assert:
 * - The title with the focus is complete and moves.
 * - The other title does not move and ends with dots.
 * - After the focus has left, the new text has dots, and it is at its start.
 * - Both titles can show their whole text, as the fit check has to know.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_focus)
{
	use_keys();
	open_page("bench/motion");
	k_sleep(ROLL_STARTS);
	zassert_equal(moves(title_of(0)), ROLLS);
	zassert_equal(has_dots(title_of(0)), !ROLLS);
	zassert_false(moves(title_of(1)));
	zassert_true(has_dots(title_of(1)));
	lvgl_lock();
	zassert_equal(reins_lvgl_can_roll(title_of(0)), ROLLS);
	zassert_equal(reins_lvgl_can_roll(title_of(1)), ROLLS);
	lvgl_unlock();

	press_key(INPUT_KEY_DOWN);
	k_sleep(ROLL_STARTS);
	zassert_true(has_dots(title_of(0)));
	zassert_equal(moves(title_of(1)), ROLLS);

	lvgl_lock();
	reins_lvgl_set_text(title_of(1), &bench_other_title);
	lvgl_unlock();
	k_sleep(ROLL_STARTS);
	zassert_equal(moves(title_of(1)), ROLLS);
	press_key(INPUT_KEY_UP);
	zassert_true(has_dots(title_of(1)));
	zassert_mem_equal(lv_label_get_text(title_of(1)), "Another title", 13);
	zassert_false(moves(title_of(1)));
}

/**
 * @brief Verify that a text with the focus stops after some rounds, so the display can rest.
 *
 * @details
 * CONFIG_REINS_LVGL_TEXT_ROLL_ROUNDS is the number of rounds. One image has 0, so its texts never
 * stop.
 *
 * Arrange:
 * - The user works with keys. The page with the long titles is open.
 *
 * Act:
 * - Wait longer than all rounds need.
 * - Give the row another value.
 * - Move the focus away and back.
 * - Give the row a short title for the same time, and then the long one again.
 * - Wait longer than all rounds need. Then delete the rows and add them again.
 *
 * Assert:
 * - The title ends with dots and stands still, also after the new value.
 * - When the focus comes back, the title moves again.
 * - The long title also moves after the short one.
 * - The title of the new row moves, although LVGL can give it the address of the old one.
 * - With 0 rounds, the title moves all the time.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_rounds)
{
#ifdef CONFIG_REINS_LVGL_TEXT_ROLL
	const bool stops = CONFIG_REINS_LVGL_TEXT_ROLL_ROUNDS > 0;
	lv_obj_t *list;
	bool added;

	use_keys();
	open_page("bench/motion");
	k_sleep(ROLL_STARTS);
	zassert_true(moves_soon(title_of(0)));

	for (int i = 0; i < MAX(CONFIG_REINS_LVGL_TEXT_ROLL_ROUNDS, 1); i++) {
		k_sleep(ROLL_ENDS);
	}
	zassert_equal(has_dots(title_of(0)), stops);
	zassert_equal(moves_soon(title_of(0)), !stops);

	lvgl_lock();
	(void)buckle_list_set_value(long_rows[0], "9 C");
	lvgl_unlock();
	k_sleep(ROLL_STARTS);
	zassert_equal(moves_soon(title_of(0)), !stops);

	press_key(INPUT_KEY_DOWN);
	press_key(INPUT_KEY_UP);
	k_sleep(ROLL_STARTS);
	zassert_true(moves_soon(title_of(0)));

	/* A text that fits does not use up its rounds. */
	set_title(0, "Short");
	for (int i = 0; i < MAX(CONFIG_REINS_LVGL_TEXT_ROLL_ROUNDS, 1); i++) {
		k_sleep(ROLL_ENDS);
	}
	set_title(0, LONG_TITLE);
	k_sleep(ROLL_STARTS);
	zassert_true(moves_soon(title_of(0)));

	for (int i = 0; i < MAX(CONFIG_REINS_LVGL_TEXT_ROLL_ROUNDS, 1); i++) {
		k_sleep(ROLL_ENDS);
	}
	zassert_equal(moves_soon(title_of(0)), !stops);
	lvgl_lock();
	list = lv_obj_get_parent(long_rows[0]);
	lv_obj_clean(list);
	added = add_long_rows(list);
	lvgl_unlock();
	zassert_true(added);
	k_sleep(ROLL_STARTS);
	zassert_true(moves_soon(title_of(0)));
#else
	ztest_test_skip();
#endif
}

/**
 * @brief Verify that long texts roll once if the user works with touch.
 *
 * @details
 * With touch, there is no focus. The user still has to be able to read the whole text.
 *
 * Arrange:
 * - The last input was a touch.
 *
 * Act:
 * - Open the page with two long titles, and wait longer than a text needs.
 *
 * Assert:
 * - First both titles move.
 * - Then both end with dots and stand still.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_touch)
{
	tap_button();
	open_page("bench/motion");
	k_sleep(ROLL_STARTS);
	zassert_equal(moves(title_of(0)), ROLLS);
	zassert_equal(moves(title_of(1)), ROLLS);
	k_sleep(ROLL_ENDS);
	zassert_true(has_dots(title_of(0)));
	zassert_true(has_dots(title_of(1)));
	zassert_false(moves(title_of(0)));
}

/**
 * @brief Verify that nothing rolls behind a dialog, and that a dialog with a blur stands still.
 *
 * @details
 * With the blur, each step of a text draws the whole page again. The test runs with and without
 * the blur.
 *
 * Arrange:
 * - The user works with keys. The title of the first row rolls.
 *
 * Act:
 * - Open a dialog with a long text on its button, and close it again.
 * - Open the page again with touch, and do the same.
 * - Open a dialog first, and the page below it. Close the dialog. Open and close another one.
 *
 * Assert:
 * - The title of the row has dots while the dialog is open. After that, it moves again with
 *   keys. With touch it does not, because the page is not new.
 * - If the page opens below the dialog, the title moves once after the first dialog has closed.
 * - The text of the button moves only without the blur.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_dialog)
{
	static const struct reins_dialog long_button = {
		.kind = REINS_DIALOG_CONFIRM,
		.title = "Stop?",
		.no = "No, the bread is not done yet",
		.answered = dialog_answered,
	};
	const bool rolls = ROLLS && !IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_BLUR);
	lv_obj_t *label;
	int id;

	dialog_before();
	use_keys();
	open_page("bench/motion");
	k_sleep(ROLL_STARTS);
	id = open_dialog(&long_button);
	label = lv_obj_get_child(dialog_element("dialog-no"), 0);
	k_sleep(ROLL_STARTS);
	zassert_true(has_dots(title_of(0)));
	zassert_equal(moves(label), rolls);
	zassert_equal(has_dots(label), !rolls);
	close_dialog(id);
	k_sleep(ROLL_STARTS);
	zassert_equal(moves(title_of(0)), ROLLS);

	open_page("bench/empty");
	tap_button();
	open_page("bench/motion");
	k_sleep(ROLL_STARTS);
	zassert_equal(moves(title_of(0)), ROLLS);
	id = open_dialog(&long_button);
	zassert_true(has_dots(title_of(0)));
	close_dialog(id);
	k_sleep(ROLL_STARTS);
	zassert_true(has_dots(title_of(0)));
	zassert_false(moves(title_of(0)));

	open_page("bench/empty");
	id = open_dialog(&long_button);
	open_page("bench/motion");
	k_sleep(ROLL_STARTS);
	zassert_true(has_dots(title_of(0)));
	close_dialog(id);
	k_sleep(ROLL_STARTS);
	zassert_equal(moves(title_of(0)), ROLLS);
	id = open_dialog(&long_button);
	close_dialog(id);
	k_sleep(ROLL_STARTS);
	zassert_false(moves(title_of(0)));
}

/**
 * @brief Verify that a text also rolls if the page sets it again and again.
 *
 * @details
 * A live value can be in the title, or next to it. Both start a new layout of the title.
 *
 * Arrange:
 * - The user works with keys. The page with the long titles is open.
 *
 * Act:
 * - Set the title of the first row every 300 ms, and give its row another value.
 *
 * Assert:
 * - The title moves, although it never had the time to wait for its start.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_live)
{
	use_keys();
	open_page("bench/motion");
	for (int i = 0; i < 6; i++) {
		lvgl_lock();
		lv_label_set_text(title_of(0), LONG_TITLE);
		(void)buckle_list_set_value(long_rows[0], i % 2 == 0 ? "9 C" : "10 C");
		lvgl_unlock();
		k_sleep(K_MSEC(300));
	}
	zassert_equal(moves(title_of(0)), ROLLS);
	zassert_equal(has_dots(title_of(0)), !ROLLS);
}

static void *blocks[512];
static size_t block_count;

/* Leave only so many blocks of 512 bytes. */
static void take_memory(size_t keep)
{
	lvgl_lock();
	while (block_count < ARRAY_SIZE(blocks) && (blocks[block_count] = lv_malloc(512)) != NULL) {
		block_count++;
	}
	for (size_t i = 0; i < keep && block_count > 0; i++) {
		lv_free(blocks[--block_count]);
	}
	lvgl_unlock();
}

static void give_memory_back(void)
{
	lvgl_lock();
	while (block_count > 0) {
		lv_free(blocks[--block_count]);
	}
	lvgl_unlock();
}

/**
 * @brief Verify that a text keeps its dots if there is little widget memory.
 *
 * @details
 * LVGL crashes if it has no memory to draw, so a text must leave enough for that.
 *
 * Arrange:
 * - The user works with keys. The page with the long titles is open.
 * - Only a few blocks of widget memory are free, in the second round some more.
 *
 * Act:
 * - Move the focus to the second row.
 *
 * Assert:
 * - The title has dots in the first round, and it moves in the second one.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_little_memory)
{
	static const uint8_t keep[] = {6, 14};

	use_keys();
	open_page("bench/motion");
	ARRAY_FOR_EACH(keep, round) {
		const bool rolls = ROLLS && round == 1;

		press_key(INPUT_KEY_UP);
		k_sleep(SETTLE);
		take_memory(keep[round]);

		press_key(INPUT_KEY_DOWN);
		k_sleep(ROLL_STARTS);
		zassert_equal(has_dots(title_of(1)), !rolls, "round %zu", round);
		zassert_equal(moves(title_of(1)), rolls, "round %zu", round);
		give_memory_back();
	}
}

/**
 * @brief Verify that a text starts and stops when the page changes its element.
 *
 * Arrange:
 * - The user works with keys. An empty page is open.
 *
 * Act:
 * - Create a list with one row. LVGL gives it the focus before it has a title.
 * - Disable the row. In the second round, hide it.
 *
 * Assert:
 * - The title moves. After the change, it has dots.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_element)
{
	use_keys();
	for (int round = 0; round < 2; round++) {
		lv_obj_t *row;

		open_page("bench/empty");
		lvgl_lock();
		row = buckle_list_add(buckle_list_create(current_container, NULL),
				      &(const struct buckle_row){.title = LONG_TITLE});
		lvgl_unlock();
		zassert_not_null(row);
		k_sleep(ROLL_STARTS);
		zassert_equal(moves(lv_obj_get_child(row, 0)), ROLLS);

		lvgl_lock();
		if (round == 0) {
			lv_obj_set_disabled(row, true);
		} else {
			lv_obj_set_hidden(row, true);
		}
		lvgl_unlock();
		k_sleep(SETTLE);
		zassert_true(has_dots(lv_obj_get_child(row, 0)));
		go_back();
	}
}

/**
 * @brief Verify that a text does not roll during a transition.
 *
 * Arrange:
 * - The user works with keys.
 *
 * Act:
 * - Open the page with the long titles, and look at the first one during the transition.
 *
 * Assert:
 * - The title has dots. After the transition, it moves.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_transition)
{
	need_transition();
	use_keys();
	zassert_ok(reins_open("bench/motion", NULL, 0));
	sync_start();
	k_sleep(K_MSEC(50));
	zassert_true(has_dots(title_of(0)));
	sync();
	k_sleep(ROLL_STARTS);
	zassert_equal(moves(title_of(0)), ROLLS);
}

/**
 * @brief Verify that a story does not wait for a text that rolls.
 *
 * @details
 * The shell waits until nothing moves. A text can roll for a long time, but it does not change
 * what the shell reports.
 *
 * Arrange:
 * - The last input was a touch, so the long titles roll once.
 *
 * Act:
 * - Ask the backend if everything stands still.
 *
 * Assert:
 * - The answer is yes, although a title moves.
 *
 * @see reins_backend::settle
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_settle)
{
#ifdef CONFIG_REINS_SHELL
	bool settled;

	tap_button();
	open_page("bench/motion");
	k_sleep(ROLL_STARTS);
	zassert_true(moves(title_of(0)));
	lvgl_lock();
	settled = reins_backend.settle();
	lvgl_unlock();
	zassert_true(settled);
#else
	ztest_test_skip();
#endif
}

#ifdef CONFIG_REINS_SHELL
static void count_whole_titles(const struct reins_element *element, void *user_data)
{
	int *count = user_data;

	if (element->text != NULL && strcmp(element->text, LONG_TITLE) == 0) {
		(*count)++;
	}
}
#endif

/**
 * @brief Verify that a story always gets the whole text, whether it rolls or not.
 *
 * @details
 * Otherwise the name of an element would change when it gets the focus.
 *
 * Arrange:
 * - The user works with keys. The title of the first row rolls, and that of the second one has
 *   dots.
 *
 * Act:
 * - Ask the backend for all elements.
 *
 * Assert:
 * - Both titles are complete.
 * - The user still sees the dots after that.
 *
 * @see reins_backend::describe
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_describe)
{
#ifdef CONFIG_REINS_SHELL
	int count = 0;

	use_keys();
	open_page("bench/motion");
	k_sleep(ROLL_STARTS);
	zassert_true(has_dots(title_of(1)));
	lvgl_lock();
	reins_backend.describe(count_whole_titles, &count);
	lvgl_unlock();
	zassert_equal(count, ROLLS ? 2 : 0, "%d", count);
	zassert_true(has_dots(title_of(1)));
#else
	ztest_test_skip();
#endif
}

/* Is the bar filled at this place, in percent? The filled part is much brighter. */
static bool is_filled(int percent)
{
	return green(BAR_WIDTH * percent / 100, BAR_TOP + 5) >
	       green(BAR_WIDTH - 2, BAR_TOP + 5) + 10;
}

static void set_bar(int value)
{
	lvgl_lock();
	lv_bar_set_value(glide_bar, value, LV_ANIM_OFF);
	lvgl_unlock();
}

/**
 * @brief Verify that a bar glides to a new value, and that nobody else has to know about it.
 *
 * @details
 * The page sets the value as always, without an animation. The bar takes 200 ms.
 *
 * Arrange:
 * - A page with a bar opens. The bar has the value 20 from the start.
 *
 * Act:
 * - Set the value to 90. After half of the time, set it to 10.
 *
 * Assert:
 * - The bar shows its first value at once.
 * - Shortly after the new value, the bar has not reached it, but it already has the new value.
 * - With the next value, it goes on from where it was, not from 90 and not from 20.
 * - At the end, it shows the last value.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_glide)
{
	open_page("bench/motion");
	/* Draw it now, so that the bar has no time to glide. */
	lvgl_lock();
	lv_refr_now(NULL);
	lvgl_unlock();
	zassert_true(is_filled(15));
	zassert_false(is_filled(25));
	k_sleep(SETTLE);

	set_bar(90);
	k_sleep(K_MSEC(100));
	zassert_true(is_filled(30));
	zassert_equal(is_filled(85), !GLIDES);
	zassert_equal(lv_bar_get_value(glide_bar), 90);

	set_bar(10);
	k_sleep(K_MSEC(50));
	zassert_equal(is_filled(25), GLIDES);
	zassert_false(is_filled(85));
	zassert_equal(lv_bar_get_value(glide_bar), 10);
	k_sleep(K_MSEC(250));
	zassert_true(is_filled(5));
	zassert_false(is_filled(15));
}

/**
 * @brief Verify that a bar does not glide behind a dialog.
 *
 * Arrange:
 * - A page with a bar is open, with a dialog above it.
 *
 * Act:
 * - Set a new value.
 *
 * Assert:
 * - The bar shows it at once.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_glide_dialog)
{
	bool filled;
	int id;

	if (IS_ENABLED(CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_BLUR) ||
	    IS_ENABLED(CONFIG_REINS_DIALOG_DIM)) {
		/* The color of a single pixel does not show it. */
		ztest_test_skip();
	}
	dialog_before();
	open_page("bench/motion");
	k_sleep(SETTLE);
	id = open_dialog(&message);
	set_bar(90);
	/* Enough to draw, but only half of the time that the bar would glide */
	k_sleep(K_MSEC(100));
	filled = is_filled(85);
	close_dialog(id);
	zassert_true(filled);
}

/**
 * @brief Verify that a story gets a constant text that LVGL cannot shorten.
 *
 * @details
 * reins_lvgl_set_text() gives a constant string to a label that does not have dots yet. If the
 * label gets its long mode after that, LVGL cannot write dots into the string.
 *
 * Arrange:
 * - A label that is too small for its text gets the text first, and then its long mode.
 *
 * Act:
 * - Ask the backend for all elements, twice.
 *
 * Assert:
 * - The text is complete each time.
 *
 * @see reins_backend::describe
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_roll_constant)
{
#ifdef CONFIG_REINS_SHELL
	int count = 0;
	lv_obj_t *label;

	open_page("bench/empty");
	lvgl_lock();
	label = lv_label_create(current_container);
	reins_lvgl_set_text(label, &bench_long_title);
	lv_label_set_long_mode(label, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_size(label, 100, 20);
	lv_refr_now(NULL);
	reins_backend.describe(count_whole_titles, &count);
	reins_backend.describe(count_whole_titles, &count);
	lvgl_unlock();
	zassert_equal(count, 2, "%d", count);
#else
	ztest_test_skip();
#endif
}

/**
 * @brief Verify that a bar jumps to its value if there is little widget memory.
 *
 * Arrange:
 * - A page with a bar is open. LVGL has just enough memory to draw.
 *
 * Act:
 * - Set a new value.
 *
 * Assert:
 * - The bar shows it at once.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_glide_little_memory)
{
	bool filled;

	open_page("bench/motion");
	k_sleep(SETTLE);
	take_memory(6);
	set_bar(90);
	k_sleep(K_MSEC(100));
	filled = is_filled(85);
	give_memory_back();
	zassert_true(filled);
}

/**
 * @brief Verify that a bar does not glide if it gets a new range.
 *
 * @details
 * With another range, the same value is at another place. The bar would first jump back.
 *
 * Arrange:
 * - A page with a bar is open. The bar goes from 0 to 100.
 *
 * Act:
 * - Let the bar go to 200, and set the value to 90.
 *
 * Assert:
 * - The bar shows the value at once.
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_glide_range)
{
	open_page("bench/motion");
	k_sleep(SETTLE);
	lvgl_lock();
	lv_bar_set_range(glide_bar, 0, 200);
	lv_bar_set_value(glide_bar, 90, LV_ANIM_OFF);
	lvgl_unlock();
	k_sleep(K_MSEC(100));
	zassert_true(is_filled(40));
	zassert_false(is_filled(50));
}

/**
 * @brief Verify that a story waits for a bar that glides.
 *
 * Arrange:
 * - A page with a bar is open.
 *
 * Act:
 * - Set a new value, and ask the backend if everything stands still. Ask again after the bar
 *   had enough time.
 *
 * Assert:
 * - The first answer is no, the second one is yes.
 *
 * @see reins_backend::settle
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_glide_settle)
{
#ifdef CONFIG_REINS_SHELL
	bool settled[2];

	open_page("bench/motion");
	k_sleep(SETTLE);
	lvgl_lock();
	lv_bar_set_value(glide_bar, 90, LV_ANIM_OFF);
	settled[0] = reins_backend.settle();
	lvgl_unlock();
	k_sleep(K_MSEC(300));
	lvgl_lock();
	settled[1] = reins_backend.settle();
	lvgl_unlock();
	zassert_equal(settled[0], !GLIDES);
	zassert_true(settled[1]);
#else
	ztest_test_skip();
#endif
}

/**
 * @brief Verify that a story does not wait for ever for a bar with a live value.
 *
 * Arrange:
 * - A page with a bar is open.
 *
 * Act:
 * - Set another value every 50 ms, and ask the backend each time if everything stands still.
 *
 * Assert:
 * - The answer is yes at some time, although the bar still glides.
 *
 * @see reins_backend::settle
 *
 * @ingroup bridle_reins_lvgl_tests
 */
ZTEST(reins_lvgl, test_glide_live)
{
#ifdef CONFIG_REINS_SHELL
	bool settled = false;
	int tries = 0;

	open_page("bench/motion");
	k_sleep(SETTLE);
	while (!settled && tries < 20) {
		k_sleep(K_MSEC(50));
		lvgl_lock();
		lv_bar_set_value(glide_bar, tries % 2 == 0 ? 90 : 10, LV_ANIM_OFF);
		settled = reins_backend.settle();
		lvgl_unlock();
		tries++;
	}
	zassert_true(settled);
	zassert_equal(tries > 1, GLIDES, "%d", tries);
#else
	ztest_test_skip();
#endif
}

ZTEST_SUITE(reins_lvgl, NULL, NULL, before, NULL, NULL);
