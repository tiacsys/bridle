/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/buckles/buckles.h>
#include <bridle/reins/reins.h>

#include "widget_memory.h"

/**
 * @defgroup bridle_reins_buckles_tests Buckles Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Smallest size of something that a finger can hit, in pixels */
#define FINGER 40

#define LONG_TEXT "A text that does not fit into any row or button on this display"

/* Page that has opened last, and its container */
static const struct reins_page *current;
static lv_obj_t *container;

static int clicks;

REINS_TEXT_DEFINE(shed_title, "Shed");

static int page_open(struct reins_page_context *ctx)
{
	current = ctx->page;
	container = reins_lvgl_container(ctx);

	return 0;
}

REINS_APP_DEFINE(shed, &shed_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(shed, main, &shed_title, struct reins_no_state, .open = page_open);
REINS_PAGE_DEFINE(shed, shelf, &shed_title, struct reins_no_state, .open = page_open);

static void count_click(lv_event_t *event)
{
	int *counter = lv_event_get_user_data(event);

	(*counter)++;
}

/*
 * Helpers
 */

static void sync(void)
{
	k_work_queue_drain(lvgl_get_workqueue(), false);
}

/* What "reins screen" reports for the element with this id */
struct search {
	const char *id;
	bool found;
	struct reins_element element;
	char text[80];
	char detail[80];
};

static void compare_id(const struct reins_element *element, void *user_data)
{
	struct search *search = user_data;

	if (element->id == NULL || strcmp(element->id, search->id) != 0) {
		return;
	}

	zassert_false(search->found, "Two elements have the id %s", search->id);
	search->found = true;
	search->element = *element;
	strncpy(search->text, element->text != NULL ? element->text : "-",
		sizeof(search->text) - 1);
	strncpy(search->detail, element->detail != NULL ? element->detail : "-",
		sizeof(search->detail) - 1);
}

static void check_element(const char *id, const char *text, const char *detail)
{
	struct search search = {.id = id};

	reins_backend.describe(compare_id, &search);
	zassert_true(search.found, "%s is not on the display", id);
	zassert_equal(search.element.kind, REINS_ELEMENT_BUTTON);
	zassert_true(search.element.usable);
	zassert_str_equal(search.text, text);
	zassert_str_equal(search.detail, detail);
}

static void count_element(const struct reins_element *element, void *user_data)
{
	int *count = user_data;

	ARG_UNUSED(element);
	(*count)++;
}

static bool is_inside(const lv_obj_t *obj, const lv_obj_t *outer)
{
	lv_area_t inner_area;
	lv_area_t outer_area;

	lv_obj_get_coords(obj, &inner_area);
	lv_obj_get_coords(outer, &outer_area);

	return inner_area.x1 >= outer_area.x1 && inner_area.x2 <= outer_area.x2 &&
	       inner_area.y1 >= outer_area.y1 && inner_area.y2 <= outer_area.y2;
}

static bool fits_finger(const lv_obj_t *obj)
{
	return lv_obj_get_width(obj) >= FINGER && lv_obj_get_height(obj) >= FINGER;
}

/*
 * The tests use LVGL on their own thread, so the UI thread must not do that meanwhile. They do
 * not hold the lock of LVGL for this, because after() runs on another thread than the test and
 * could not release it.
 */
static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	zassert_ok(reins_home());
	lvgl_timer_handler_pause();
	sync();
	clicks = 0;
}

static void after(void *fixture)
{
	ARG_UNUSED(fixture);

	lv_obj_clean(container);
	lvgl_timer_handler_resume();
}

/**
 * @brief Verify that a row reports its title and its value, and that the value can change.
 *
 * @details
 * A story identifies a row by its id, and reads its title and its value.
 *
 * Arrange:
 * - The home page "shed/main" is open.
 * - Add one row with a value, and one with an icon and without a value.
 *
 * Act:
 * - Change the value of the first row, remove it, and add it again.
 * - Give a value to the second row.
 *
 * Assert:
 * - After each step, the elements on the display have the title as text and the value as
 *   detail.
 * - There are never more than these two elements, so a value is not an element of its own.
 *
 * @see buckle_list_add()
 * @see buckle_list_set_value()
 *
 * @ingroup bridle_reins_buckles_tests
 */
ZTEST(reins_buckles, test_row_value)
{
	lv_obj_t *list = buckle_list_create(container, NULL);
	lv_obj_t *paint;
	lv_obj_t *tools;
	int elements = 0;

	zassert_not_null(list);
	paint = buckle_list_add(
		list, &(struct buckle_row){.id = "paint", .title = "Paint", .value = "Red"});
	tools = buckle_list_add(
		list,
		&(struct buckle_row){.id = "tools", .title = "Tools", .icon = LV_SYMBOL_SETTINGS});
	zassert_not_null(paint);
	zassert_not_null(tools);
	lv_obj_update_layout(container);
	check_element("paint", "Paint", "Red");
	check_element("tools", "Tools", "-");

	zassert_ok(buckle_list_set_value(paint, "Dark blue"));
	check_element("paint", "Paint", "Dark blue");
	zassert_ok(buckle_list_set_value(paint, NULL));
	check_element("paint", "Paint", "-");
	zassert_ok(buckle_list_set_value(paint, NULL));
	zassert_ok(buckle_list_set_value(paint, "Green"));
	zassert_ok(buckle_list_set_value(tools, "12"));
	lv_obj_update_layout(container);
	check_element("paint", "Paint", "Green");
	check_element("tools", "Tools", "12");

	reins_backend.describe(count_element, &elements);
	zassert_equal(elements, 2);
}

/**
 * @brief Verify what a row does when the user selects it.
 *
 * @details
 * Arrange:
 * - The home page "shed/main" is open.
 * - Add three rows: one calls a function, one opens "shed/shelf", and one does both.
 *
 * Act:
 * - Click each row. Go back to the home page in between.
 * - Click a row whose page does not exist.
 *
 * Assert:
 * - The function was called for the first and the last row, with its user data.
 * - The page has opened for the last two.
 * - The page that does not exist leaves the home page open.
 *
 * @see buckle_row::page
 * @see buckle_row::clicked
 *
 * @ingroup bridle_reins_buckles_tests
 */
ZTEST(reins_buckles, test_select_row)
{
	static const struct {
		struct buckle_row row;
		int clicks;
		const char *page;
	} cases[] = {
		{{.title = "Call", .clicked = count_click, .user_data = &clicks}, 1, "shed/main"},
		{{.title = "Open", .page = "shed/shelf"}, 0, "shed/shelf"},
		{{.title = "Both",
		  .page = "shed/shelf",
		  .clicked = count_click,
		  .user_data = &clicks},
		 1,
		 "shed/shelf"},
		{{.title = "Missing", .page = "shed/none"}, 0, "shed/main"},
	};

	ARRAY_FOR_EACH(cases, i) {
		const char *title = cases[i].row.title;
		lv_obj_t *list = buckle_list_create(container, NULL);
		lv_obj_t *row = buckle_list_add(list, &cases[i].row);

		zassert_not_null(row);
		clicks = 0;
		lv_obj_send_event(row, LV_EVENT_CLICKED, NULL);
		sync();
		zassert_equal(clicks, cases[i].clicks, "%d clicks for %s", clicks, title);
		zassert_equal_ptr(current, reins_page_find(cases[i].page), "%s for %s",
				  current->name, title);
		zassert_ok(reins_home());
		sync();
		lv_obj_clean(container);
	}
}

/**
 * @brief Verify that long texts do not break a row, and that a finger can hit it.
 *
 * @details
 * Arrange:
 * - The home page "shed/main" is open.
 *
 * Act:
 * - Add three rows: with a long title, with a long value, and with both.
 *
 * Assert:
 * - Each row is large enough for a finger, and inside the list.
 * - Title and value are inside the row and do not overlap.
 * - The title has at least a third of the width, also next to a long value.
 *
 * @see buckle_list_add()
 *
 * @ingroup bridle_reins_buckles_tests
 */
ZTEST(reins_buckles, test_long_texts)
{
	static const struct buckle_row rows[] = {
		{.title = LONG_TEXT, .value = "On"},
		{.title = "Title", .value = LONG_TEXT},
		{.title = LONG_TEXT, .value = LONG_TEXT},
	};
	lv_obj_t *list = buckle_list_create(container, NULL);

	ARRAY_FOR_EACH(rows, i) {
		lv_obj_t *row = buckle_list_add(list, &rows[i]);
		lv_obj_t *title = lv_obj_get_child(row, 0);
		lv_obj_t *value = lv_obj_get_child(row, 1);
		lv_area_t title_area;
		lv_area_t value_area;

		lv_obj_update_layout(container);
		zassert_true(fits_finger(row));
		zassert_true(is_inside(row, list));
		zassert_true(is_inside(title, row));
		zassert_true(is_inside(value, row));
		lv_obj_get_coords(title, &title_area);
		lv_obj_get_coords(value, &value_area);
		zassert_true(title_area.x2 < value_area.x1);
		zassert_true(lv_obj_get_width(title) >= lv_obj_get_width(row) / 3, "%d of %d",
			     lv_obj_get_width(title), lv_obj_get_width(row));
	}
}

/**
 * @brief Verify that all variants of the button bar fit and work.
 *
 * @details
 * Arrange:
 * - The home page "shed/main" is open.
 *
 * Act:
 * - Create bars with none, one and two buttons, each with and without the button back.
 * - Click every button.
 * - Create a bar with three buttons.
 *
 * Assert:
 * - Each button is large enough for a finger, inside the bar, and does not overlap others.
 * - Each click calls the function of the button.
 * - The buttons report their titles, and the one that leads back has the id "back".
 * - Three buttons are too many, there is no bar then.
 *
 * @see buckle_button_bar_create()
 *
 * @ingroup bridle_reins_buckles_tests
 */
ZTEST(reins_buckles, test_button_bar)
{
	static int others;
	static const struct buckle_button buttons[] = {
		{.id = "save", .title = "Save", .clicked = count_click, .user_data = &others},
		{.id = "drop", .title = LONG_TEXT, .clicked = count_click, .user_data = &others},
		{.id = "more", .title = "More", .clicked = count_click, .user_data = &others},
	};

	for (int i = 0; i < 6; i++) {
		size_t count = i / 2;
		bool with_back = i % 2 == 1;
		const struct buckle_button_bar desc = {
			.buttons = buttons,
			.count = count,
			.back = with_back ? count_click : NULL,
		};
		lv_obj_t *bar = buckle_button_bar_create(container, &desc);
		int32_t end = -1;

		zassert_not_null(bar);
		zassert_equal(lv_obj_get_child_count(bar), count + (with_back ? 1 : 0));
		lv_obj_update_layout(container);
		if (count > 0) {
			check_element("save", "Save", "-");
		}
		if (with_back) {
			check_element("back", "-", "-");
		}

		others = 0;
		for (uint32_t n = 0; n < lv_obj_get_child_count(bar); n++) {
			lv_obj_t *button = lv_obj_get_child(bar, n);
			lv_area_t area;

			lv_obj_get_coords(button, &area);
			zassert_true(fits_finger(button));
			zassert_true(is_inside(button, bar));
			zassert_true(area.x1 > end, "Buttons overlap");
			end = area.x2;
			if (!with_back || n > 0) {
				lv_obj_send_event(button, LV_EVENT_CLICKED, NULL);
			}
		}
		zassert_equal(others, count);
		lv_obj_delete(bar);
	}

	zassert_is_null(buckle_button_bar_create(
		container, &(struct buckle_button_bar){.buttons = buttons, .count = 3}));
	zassert_equal(lv_obj_get_child_count(container), 0);
}

/*
 * Memory
 */

static lv_obj_t *test_list;

static lv_obj_t *create_list(void)
{
	return buckle_list_create(container, "list");
}

static lv_obj_t *create_row(void)
{
	return buckle_list_add(test_list, &(struct buckle_row){.id = "row",
							       .title = LONG_TEXT,
							       .icon = LV_SYMBOL_HOME,
							       .value = LONG_TEXT,
							       .page = "shed",
							       .clicked = count_click});
}

static lv_obj_t *create_bar(void)
{
	static const struct buckle_button buttons[] = {
		{.id = "one", .title = LONG_TEXT, .clicked = count_click},
		{.id = "two", .title = LONG_TEXT, .clicked = count_click},
	};

	return buckle_button_bar_create(
		container,
		&(struct buckle_button_bar){
			.id = "bar", .buttons = buttons, .count = 2, .back = count_click});
}

/**
 * @brief Verify that no component crashes or leaves something behind without memory.
 *
 * @details
 * LVGL itself crashes if there is no memory for a style. The components must never get
 * that far.
 *
 * Arrange:
 * - The home page "shed/main" is open, with an empty list.
 * - Create and delete each component once, so that LVGL has its own memory.
 *
 * Act:
 * - Use up all widget memory, except for one free piece. Its size grows from 0 to 12 KB.
 * - Each time, create a list, a row and a bar, and delete it if it exists.
 *
 * Assert:
 * - Nothing is created with 0 bytes, and everything with 12 KB.
 * - If there is not enough memory, the function returns NULL.
 * - After each step, exactly as much memory is in use as before.
 *
 * @see buckle_list_create()
 * @see buckle_list_add()
 * @see buckle_button_bar_create()
 *
 * @ingroup bridle_reins_buckles_tests
 */
ZTEST(reins_buckles, test_out_of_memory)
{
	static lv_obj_t *(*const create[])(void) = {create_list, create_row, create_bar};

	test_list = buckle_list_create(container, NULL);
	ARRAY_FOR_EACH(create, i) {
		bool created = false;
		size_t start;

		lv_obj_delete(create[i]());
		start = widget_memory_used();

		for (size_t size = 0; size <= 12288; size += 48) {
			lv_obj_t *obj;
			size_t before_it;

			widget_memory_leave(size);
			before_it = widget_memory_used();
			obj = create[i]();
			zassert_true(size > 0 || obj == NULL);
			zassert_true(obj != NULL || !created, "%zu bytes are less than before",
				     size);
			if (obj != NULL) {
				if (!created) {
					TC_PRINT("Part %zu needs %zu bytes, and asks for %zu\n", i,
						 widget_memory_used() - before_it, size);
				}
				created = true;
				lv_obj_delete(obj);
			}
			widget_memory_release();
			zassert_equal(widget_memory_used(), start,
				      "%zu bytes instead of %zu, with %zu free",
				      widget_memory_used(), start, size);
		}
		zassert_true(created);
	}
}

/**
 * @brief Verify that a row keeps its value if there is no memory for a new one.
 *
 * @details
 * Arrange:
 * - The home page "shed/main" is open, with a row with a value and one without.
 * - Use up all widget memory.
 *
 * Act:
 * - Set a long value for both rows.
 *
 * Assert:
 * - Both calls return -ENOMEM.
 * - The first row still has its old value, and the second one has none.
 *
 * @see buckle_list_set_value()
 *
 * @ingroup bridle_reins_buckles_tests
 */
ZTEST(reins_buckles, test_value_out_of_memory)
{
	lv_obj_t *list = buckle_list_create(container, NULL);
	lv_obj_t *with = buckle_list_add(
		list, &(struct buckle_row){.id = "with", .title = "With", .value = "Old"});
	lv_obj_t *without =
		buckle_list_add(list, &(struct buckle_row){.id = "without", .title = "Without"});

	lv_obj_update_layout(container);
	widget_memory_leave(0);
	zassert_equal(buckle_list_set_value(with, LONG_TEXT), -ENOMEM);
	zassert_equal(buckle_list_set_value(without, LONG_TEXT), -ENOMEM);
	widget_memory_release();

	check_element("with", "With", "Old");
	check_element("without", "Without", "-");
}

ZTEST_SUITE(reins_buckles, NULL, NULL, before, after, NULL);
