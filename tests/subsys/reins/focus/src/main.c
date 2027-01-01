/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>

#include <zephyr/device.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log_backend.h>
#include <zephyr/logging/log_ctrl.h>
#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_zephyr.h>

#include <bridle/reins/backends/lvgl.h>
#include <bridle/reins/reins.h>

/**
 * @defgroup bridle_reins_focus_tests Reins Focus Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* Longer than LVGL needs to read the touch panel, to scroll and to draw */
#define SETTLE K_MSEC(600)

#define MAX_BUTTONS  12
#define PAGE_CHANGES 100

static const struct device *const keys = DEVICE_DT_GET(DT_NODELABEL(reins_sim_keys));
static const struct device *const mouse = DEVICE_DT_GET(DT_CHOSEN(zephyr_touch));

/* The page that has opened last, and its widgets */
static const struct reins_page *current;
static lv_obj_t *container;
static lv_obj_t *buttons[MAX_BUTTONS];
static lv_obj_t *slider;
static lv_obj_t *spinbox;
static lv_obj_t *cards[2];

/* For the next time that the list opens */
static int list_length;
static bool list_disabled_last;

static int clicks;
static int back_requests;
static atomic_t warnings;

/*
 * Log backend that counts the warnings
 */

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
 * Test app: the menu opens the other two pages.
 */

REINS_TEXT_DEFINE(desk_title, "Desk");

static void open_clicked(lv_event_t *event)
{
	reins_open(lv_event_get_user_data(event), NULL, 0);
}

static void count_clicked(lv_event_t *event)
{
	ARG_UNUSED(event);

	clicks++;
}

static lv_obj_t *add_button(const char *text, lv_event_cb_t clicked, void *data)
{
	lv_obj_t *button = lv_button_create(container);
	lv_obj_t *label = lv_label_create(button);

	lv_label_set_text(label, text);
	lv_obj_add_event_cb(button, clicked, LV_EVENT_CLICKED, data);

	return button;
}

static void start_page(struct reins_page_context *ctx)
{
	current = ctx->page;
	container = reins_lvgl_container(ctx);
	lv_obj_set_flex_flow(container, LV_FLEX_FLOW_COLUMN);
	lv_obj_set_style_pad_all(container, 12, 0);
	lv_obj_set_style_pad_row(container, 12, 0);
}

static int menu_open(struct reins_page_context *ctx)
{
	start_page(ctx);
	buttons[0] = add_button("Values", open_clicked, "desk/values");
	buttons[1] = add_button("List", open_clicked, "desk/list");
	buttons[2] = add_button("Broken", open_clicked, "desk/broken");

	return 0;
}

static int values_open(struct reins_page_context *ctx)
{
	start_page(ctx);
	slider = lv_slider_create(container);
	lv_obj_set_width(slider, 200);
	lv_slider_set_value(slider, 50, LV_ANIM_OFF);
	buttons[0] = add_button("Click", count_clicked, NULL);

	return 0;
}

static bool values_action(struct reins_page_context *ctx, reins_action_t action)
{
	ARG_UNUSED(ctx);

	if (action == REINS_ACTION_BACK) {
		back_requests++;
	}

	return false;
}

/* The first button is below the visible part. */
static int list_open(struct reins_page_context *ctx)
{
	lv_obj_t *space;

	start_page(ctx);
	space = lv_obj_create(container);
	lv_obj_set_size(space, 100, 300);
	for (int i = 0; i < list_length; i++) {
		buttons[i] = add_button("Entry", open_clicked, "desk/values");
	}
	if (list_disabled_last) {
		lv_obj_add_state(buttons[list_length - 1], LV_STATE_DISABLED);
	}

	return 0;
}

/* Two rows with two buttons, and one more that is far away on the right */
static int grid_open(struct reins_page_context *ctx)
{
	static const lv_point_t positions[] = {
		{10, 10}, {110, 10}, {10, 90}, {110, 90}, {230, 180}};

	current = ctx->page;
	container = reins_lvgl_container(ctx);
	ARRAY_FOR_EACH(positions, i) {
		buttons[i] = add_button("Cell", count_clicked, NULL);
		lv_obj_set_size(buttons[i], 80, 40);
		lv_obj_set_pos(buttons[i], positions[i].x, positions[i].y);
	}

	return 0;
}

/* A wide button, and two more that cover its left and its right end. They start a bit lower. */
static int overlap_open(struct reins_page_context *ctx)
{
	static const lv_area_t areas[] = {
		{24, 78, 215, 89}, {20, 70, 91, 109}, {150, 70, 219, 109}};

	current = ctx->page;
	container = reins_lvgl_container(ctx);
	ARRAY_FOR_EACH(areas, i) {
		buttons[i] = add_button("", count_clicked, NULL);
		lv_obj_set_size(buttons[i], lv_area_get_width(&areas[i]),
				lv_area_get_height(&areas[i]));
		lv_obj_set_pos(buttons[i], areas[i].x1, areas[i].y1);
	}

	return 0;
}

static lv_obj_t *add_card(int32_t y)
{
	lv_obj_t *card = lv_obj_create(container);

	lv_obj_set_style_pad_all(card, 0, 0);
	lv_obj_set_style_border_width(card, 0, 0);
	lv_obj_set_size(card, 320, 100);
	lv_obj_set_pos(card, 0, y);

	return card;
}

static lv_obj_t *add_to_card(lv_obj_t *card, int32_t x, int32_t y)
{
	lv_obj_t *button = lv_button_create(card);

	lv_obj_set_size(button, 60, 30);
	lv_obj_set_pos(button, x, y);

	return button;
}

/*
 * Two cards. In the first one, the second button is far away from the first one. The button of the
 * second card is closer to it.
 */
static int cards_open(struct reins_page_context *ctx)
{
	start_page(ctx);
	lv_obj_set_layout(container, LV_LAYOUT_NONE);
	lv_obj_set_style_pad_all(container, 0, 0);
	cards[0] = add_card(0);
	cards[1] = add_card(120);
	buttons[0] = add_to_card(cards[0], 0, 0);
	buttons[1] = add_to_card(cards[0], 240, 60);
	buttons[2] = add_to_card(cards[1], 70, 0);

	return 0;
}

/* Higher than the display, and nothing that can have the focus */
static int text_open(struct reins_page_context *ctx)
{
	lv_obj_t *label;

	start_page(ctx);
	label = lv_label_create(container);
	lv_label_set_text(label, "Long text");
	lv_obj_set_height(label, 500);

	return 0;
}

static int number_open(struct reins_page_context *ctx)
{
	start_page(ctx);
	spinbox = lv_spinbox_create(container);
	lv_spinbox_set_range(spinbox, 0, 999);
	lv_spinbox_set_digit_count(spinbox, 3);

	return 0;
}

static int broken_open(struct reins_page_context *ctx)
{
	lv_button_create(reins_lvgl_container(ctx));

	return -EIO;
}

REINS_APP_DEFINE(desk, &desk_title, "menu", struct reins_no_state);
REINS_PAGE_DEFINE(desk, menu, &desk_title, struct reins_no_state, .open = menu_open);
REINS_PAGE_DEFINE(desk, values, &desk_title, struct reins_no_state, .open = values_open,
		  .action = values_action);
REINS_PAGE_DEFINE(desk, list, &desk_title, struct reins_no_state, .open = list_open);
REINS_PAGE_DEFINE(desk, grid, &desk_title, struct reins_no_state, .open = grid_open);
REINS_PAGE_DEFINE(desk, overlap, &desk_title, struct reins_no_state, .open = overlap_open);
REINS_PAGE_DEFINE(desk, cards, &desk_title, struct reins_no_state, .open = cards_open);
REINS_PAGE_DEFINE(desk, text, &desk_title, struct reins_no_state, .open = text_open);
REINS_PAGE_DEFINE(desk, number, &desk_title, struct reins_no_state, .open = number_open);
REINS_PAGE_DEFINE(desk, broken, &desk_title, struct reins_no_state, .open = broken_open);

/*
 * Helpers
 */

static bool has_touch(void)
{
	return IS_ENABLED(CONFIG_LV_Z_POINTER_INPUT);
}

/* Wait for the input thread and for the page change, but not until it is drawn. */
static void sync(void)
{
	k_sleep(K_MSEC(10));
	k_work_queue_drain(lvgl_get_workqueue(), false);
}

static void key(uint16_t code)
{
	zassert_ok(input_report_key(keys, code, 1, true, K_FOREVER));
	zassert_ok(input_report_key(keys, code, 0, true, K_FOREVER));
	sync();
}

/* Turn the mouse wheel, positive steps are towards the user and mean next. */
static void turn(int32_t steps)
{
	zassert_ok(input_report_rel(mouse, INPUT_REL_WHEEL, -steps, true, K_FOREVER));
	sync();
}

static void tap(lv_obj_t *obj)
{
	lv_area_t area;

	lvgl_lock();
	lv_obj_update_layout(obj);
	lv_obj_get_coords(obj, &area);
	lvgl_unlock();

	input_report_abs(mouse, INPUT_ABS_X, (area.x1 + area.x2) / 2, false, K_FOREVER);
	input_report_abs(mouse, INPUT_ABS_Y, (area.y1 + area.y2) / 2, false, K_FOREVER);
	input_report_key(mouse, INPUT_BTN_TOUCH, 1, true, K_FOREVER);
	k_sleep(K_MSEC(150));
	input_report_key(mouse, INPUT_BTN_TOUCH, 0, true, K_FOREVER);
	k_sleep(K_MSEC(150));
}

static void open_page(const char *name)
{
	zassert_ok(reins_open(name, NULL, 0));
	sync();
}

static bool has_state(lv_obj_t *obj, lv_state_t state)
{
	bool result;

	lvgl_lock();
	result = lv_obj_has_state(obj, state);
	lvgl_unlock();

	return result;
}

static bool in_view(lv_obj_t *obj)
{
	lv_area_t area;

	lvgl_lock();
	lv_obj_update_layout(obj);
	lv_obj_get_coords(obj, &area);
	lvgl_unlock();

	return area.y1 >= 0 && area.y2 < 240;
}

static int32_t slider_value(void)
{
	int32_t value;

	lvgl_lock();
	value = lv_slider_get_value(slider);
	lvgl_unlock();

	return value;
}

/* How far the page can still scroll up or down */
static int32_t scroll_rest(bool down)
{
	int32_t rest;

	lvgl_lock();
	rest = down ? lv_obj_get_scroll_bottom(container) : lv_obj_get_scroll_top(container);
	lvgl_unlock();

	return rest;
}

static int32_t spinbox_value(void)
{
	int32_t value;

	lvgl_lock();
	value = lv_spinbox_get_value(spinbox);
	lvgl_unlock();

	return value;
}

#define assert_visible(_name)                                                                      \
	zassert_equal_ptr(current, reins_page_find(_name), "%s is open instead of %s",             \
			  current->name, _name)

/* The user sees that this widget has the focus. */
#define assert_focus(_obj) zassert_true(has_state(_obj, LV_STATE_FOCUSED | LV_STATE_FOCUS_KEY))

#define assert_no_focus(_obj) zassert_false(has_state(_obj, LV_STATE_FOCUS_KEY))

/* Start each test on the menu, with a visible focus on its first button. */
static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	list_length = MAX_BUTTONS;
	list_disabled_last = false;
	clicks = 0;
	back_requests = 0;

	open_page("desk/values");
	zassert_ok(reins_home());
	sync();
	assert_visible("desk/menu");

	/* At most one step to show the focus, and one for each button */
	for (int i = 0; i < 4 && !has_state(buttons[0], LV_STATE_FOCUS_KEY); i++) {
		turn(1);
	}
	assert_focus(buttons[0]);
	k_sleep(SETTLE);
	atomic_clear(&warnings);
}

/**
 * @brief Verify that an app can be used with keys only.
 *
 * @details
 * The test presses keys of the simulated keyboard. So it covers the devicetree mapping,
 * the queue of the actions, and the focus.
 *
 * Arrange:
 * - The home page "desk/menu" is open with three buttons, and the focus is visible
 *   on the first one.
 *
 * Act:
 * - Open "desk/values" with Enter, go to its button and click it.
 * - Go back with Esc, open "desk/list" with the second button, and "desk/values" from
 *   there.
 * - Press Home.
 *
 * Assert:
 * - Each key opens the expected page.
 * - On "desk/values", the slider has the focus first, and then the button.
 * - The button was clicked once.
 * - Home leads to "desk/menu".
 *
 * @see REINS_ACTION_PREVIOUS
 * @see REINS_ACTION_NEXT
 * @see REINS_ACTION_SELECT
 * @see REINS_ACTION_BACK
 * @see REINS_ACTION_HOME
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_keys_only)
{
	key(INPUT_KEY_ENTER);
	assert_visible("desk/values");
	assert_focus(slider);

	key(INPUT_KEY_DOWN);
	assert_focus(buttons[0]);
	assert_no_focus(slider);
	key(INPUT_KEY_ENTER);
	zassert_equal(clicks, 1);

	key(INPUT_KEY_ESC);
	assert_visible("desk/menu");
	key(INPUT_KEY_DOWN);
	key(INPUT_KEY_ENTER);
	assert_visible("desk/list");
	key(INPUT_KEY_ENTER);
	assert_visible("desk/values");

	key(INPUT_KEY_HOME);
	assert_visible("desk/menu");
}

/**
 * @brief Verify that the mouse wheel of the simulator works like a knob with a button.
 *
 * @details
 * The wheel reports steps, and the middle button is the button of the knob.
 *
 * Arrange:
 * - The home page "desk/menu" is open with three buttons, and the focus is visible
 *   on the first one.
 *
 * Act:
 * - Turn the wheel two steps towards the user, then one step back.
 * - Press the middle button.
 *
 * Assert:
 * - The focus moves to the third button, and then to the second one.
 * - "desk/list" opens.
 *
 * @see REINS_ACTION_PREVIOUS
 * @see REINS_ACTION_NEXT
 * @see REINS_ACTION_SELECT
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_mouse_wheel)
{
	turn(2);
	assert_focus(buttons[2]);
	turn(-1);
	assert_focus(buttons[1]);

	zassert_ok(input_report_key(mouse, INPUT_BTN_MIDDLE, 1, true, K_FOREVER));
	zassert_ok(input_report_key(mouse, INPUT_BTN_MIDDLE, 0, true, K_FOREVER));
	sync();
	assert_visible("desk/list");
}

/**
 * @brief Verify that previous and next follow the order of the widgets and wrap around.
 *
 * @details
 * In a simple page like this one, it is the order in which the page creates them.
 *
 * Arrange:
 * - The home page "desk/menu" is open with three buttons, and the focus is visible
 *   on the first one.
 *
 * Act:
 * - Go to the next button three times, then to the previous one.
 *
 * Assert:
 * - The focus moves over the second and the third button back to the first one.
 * - After that, it wraps around to the third button.
 *
 * @see REINS_ACTION_PREVIOUS
 * @see REINS_ACTION_NEXT
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_order)
{
	for (int i = 1; i <= 3; i++) {
		turn(1);
		assert_focus(buttons[i % 3]);
	}
	turn(-1);
	assert_focus(buttons[2]);
}

/**
 * @brief Verify that a widget that is added later is in the right place.
 *
 * @details
 * LVGL itself would put the new button behind all others. The order has to follow the containers
 * instead, because the user sees the new button in the first card.
 *
 * Arrange:
 * - Open "desk/cards". It has two buttons in the first card and one in the second card.
 *
 * Act:
 * - Add a button to the first card.
 * - Go to the next button four times, then to the previous one twice.
 *
 * Assert:
 * - The focus goes to the second button, the new one, the button of the second card, and back to
 *   the first button.
 * - After that, it goes to the button of the second card, and to the new one.
 *
 * @see REINS_ACTION_PREVIOUS
 * @see REINS_ACTION_NEXT
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_order_added_later)
{
	open_page("desk/cards");
	lvgl_lock();
	buttons[3] = add_to_card(cards[0], 120, 60);
	lvgl_unlock();
	assert_focus(buttons[0]);

	turn(1);
	assert_focus(buttons[1]);
	turn(1);
	assert_focus(buttons[3]);
	turn(1);
	assert_focus(buttons[2]);
	turn(1);
	assert_focus(buttons[0]);

	turn(-1);
	assert_focus(buttons[2]);
	turn(-1);
	assert_focus(buttons[3]);
}

/**
 * @brief Verify that a direction stays in the same container as long as possible.
 *
 * @details
 * The button of the second card is closer to the first button than the second button of the same
 * card.
 *
 * Arrange:
 * - Open "desk/cards". The first button has the focus.
 *
 * Act:
 * - Press right, then down.
 *
 * Assert:
 * - The focus goes to the second button of the same card.
 * - There is nothing below it in this card, so the focus goes to the second card.
 *
 * @see REINS_ACTION_RIGHT
 * @see REINS_ACTION_DOWN
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_directions_container)
{
	open_page("desk/cards");
	assert_focus(buttons[0]);

	key(INPUT_KEY_RIGHT);
	assert_focus(buttons[1]);
	key(INPUT_KEY_DOWN);
	assert_focus(buttons[2]);
}

/**
 * @brief Verify that a direction reaches widgets that cover each other.
 *
 * @details
 * On a small display, the widgets of a page can overlap. A user who only has directions must
 * still get to each of them.
 *
 * Arrange:
 * - Open "desk/overlap". The wide button has the focus. The two others cover its ends, and
 *   their centers are lower.
 *
 * Act:
 * - Press right, left, then up.
 * - Press down, then up.
 * - Press up again.
 *
 * Assert:
 * - The focus goes to the right button, to the left one, and back to the wide one.
 * - Down leads to a lower button, and up back again.
 * - There is nothing above the wide button, so it keeps the focus.
 *
 * @see REINS_ACTION_UP
 * @see REINS_ACTION_DOWN
 * @see REINS_ACTION_LEFT
 * @see REINS_ACTION_RIGHT
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_directions_overlap)
{
	open_page("desk/overlap");
	assert_focus(buttons[0]);

	key(INPUT_KEY_RIGHT);
	assert_focus(buttons[2]);
	key(INPUT_KEY_LEFT);
	assert_focus(buttons[1]);
	key(INPUT_KEY_UP);
	assert_focus(buttons[0]);

	key(INPUT_KEY_DOWN);
	assert_focus(buttons[1]);
	key(INPUT_KEY_UP);
	assert_focus(buttons[0]);
	key(INPUT_KEY_UP);
	assert_focus(buttons[0]);
}

/**
 * @brief Verify that up and down scroll a page if there is no widget on that side.
 *
 * @details
 * The page "desk/text" has only text, which is higher than the display.
 *
 * Arrange:
 * - Open "desk/text". It shows the beginning of the text.
 *
 * Act:
 * - Press down once, then two more times.
 * - Press up three times.
 *
 * Assert:
 * - The first key scrolls a part of the page.
 * - After that, the end of the text is visible, and then the beginning again.
 *
 * @see REINS_ACTION_UP
 * @see REINS_ACTION_DOWN
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_scroll_text)
{
	open_page("desk/text");
	zassert_equal(scroll_rest(false), 0);

	key(INPUT_KEY_DOWN);
	k_sleep(SETTLE);
	zassert_true(scroll_rest(false) > 0);
	zassert_true(scroll_rest(true) > 0);
	for (int i = 0; i < 2; i++) {
		key(INPUT_KEY_DOWN);
		k_sleep(SETTLE);
	}
	zassert_equal(scroll_rest(true), 0);

	for (int i = 0; i < 3; i++) {
		key(INPUT_KEY_UP);
		k_sleep(SETTLE);
	}
	zassert_equal(scroll_rest(false), 0);
}

/**
 * @brief Verify that a direction moves the focus to the nearest widget on that side.
 *
 * @details
 * The page "desk/grid" has two rows with two buttons, and a fifth button further to the right and
 * below them.
 *
 * Arrange:
 * - Open "desk/grid". The first button has the focus.
 *
 * Act:
 * - Press left and up.
 * - Press right, down, left and up.
 * - Press right and right again, then left.
 * - Disable the second button and hide the third one. Go to the first button, and press down
 *   and right.
 *
 * Assert:
 * - At the edge, the focus stays where it is.
 * - The focus goes around the four buttons, back to the first one.
 * - There is no button in the same row any more, so the focus goes to the fifth one, and from there
 *   back to the nearest one.
 * - The focus skips the disabled and the hidden button and goes to the fourth one.
 *
 * @see REINS_ACTION_UP
 * @see REINS_ACTION_DOWN
 * @see REINS_ACTION_LEFT
 * @see REINS_ACTION_RIGHT
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_directions)
{
	open_page("desk/grid");
	key(INPUT_KEY_LEFT);
	key(INPUT_KEY_UP);
	assert_focus(buttons[0]);

	key(INPUT_KEY_RIGHT);
	assert_focus(buttons[1]);
	key(INPUT_KEY_DOWN);
	assert_focus(buttons[3]);
	key(INPUT_KEY_LEFT);
	assert_focus(buttons[2]);
	key(INPUT_KEY_UP);
	assert_focus(buttons[0]);

	key(INPUT_KEY_RIGHT);
	key(INPUT_KEY_RIGHT);
	assert_focus(buttons[4]);
	key(INPUT_KEY_LEFT);
	assert_focus(buttons[3]);

	lvgl_lock();
	lv_obj_add_state(buttons[1], LV_STATE_DISABLED);
	lv_obj_set_hidden(buttons[2], true);
	lv_group_focus_obj(buttons[0]);
	lvgl_unlock();
	key(INPUT_KEY_DOWN);
	assert_focus(buttons[3]);
	lvgl_lock();
	lv_group_focus_obj(buttons[0]);
	lvgl_unlock();
	key(INPUT_KEY_RIGHT);
	assert_focus(buttons[3]);
}

/**
 * @brief Verify that the arrow keys change a value while the user edits it.
 *
 * @details
 * Select starts and ends editing. In between, the other actions change the value and do
 * not move the focus.
 *
 * Arrange:
 * - Open "desk/values". Its slider has the focus and the value 50.
 *
 * Act:
 * - Press Enter, three times right and once left.
 * - Turn the mouse wheel by two steps and one back.
 * - Press Enter again, and once down.
 *
 * Assert:
 * - While editing, the slider has the state LV_STATE_EDITED and keeps the focus. Its
 *   value is 52 after the keys, and 53 after the wheel.
 * - After that, the state is gone, the value is still 53, and the focus is on the
 *   button.
 *
 * @see REINS_ACTION_LEFT
 * @see REINS_ACTION_RIGHT
 * @see REINS_ACTION_PREVIOUS
 * @see REINS_ACTION_NEXT
 * @see REINS_ACTION_SELECT
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_edit)
{
	open_page("desk/values");
	assert_focus(slider);

	key(INPUT_KEY_ENTER);
	zassert_true(has_state(slider, LV_STATE_EDITED));
	key(INPUT_KEY_RIGHT);
	key(INPUT_KEY_RIGHT);
	key(INPUT_KEY_RIGHT);
	key(INPUT_KEY_LEFT);
	zassert_equal(slider_value(), 52);
	turn(2);
	turn(-1);
	zassert_equal(slider_value(), 53);
	assert_focus(slider);

	key(INPUT_KEY_ENTER);
	zassert_false(has_state(slider, LV_STATE_EDITED));
	key(INPUT_KEY_DOWN);
	zassert_equal(slider_value(), 53);
	assert_focus(buttons[0]);
}

/**
 * @brief Verify that back ends editing first, and that the page does not notice it.
 *
 * @details
 * The page counts how often it gets the action back.
 *
 * Arrange:
 * - Open "desk/values", and start editing the slider.
 *
 * Act:
 * - Press Esc twice.
 *
 * Assert:
 * - After the first time, the slider is not edited any more, but keeps the focus. The
 *   same page is open, and it has not received the action.
 * - After the second time, the page has received it once, and "desk/menu" is open.
 *
 * @see REINS_ACTION_BACK
 * @see reins_page::action
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_edit_back)
{
	open_page("desk/values");
	key(INPUT_KEY_ENTER);
	key(INPUT_KEY_RIGHT);

	key(INPUT_KEY_ESC);
	zassert_false(has_state(slider, LV_STATE_EDITED));
	assert_focus(slider);
	assert_visible("desk/values");
	zassert_equal(back_requests, 0);

	key(INPUT_KEY_ESC);
	assert_visible("desk/menu");
	zassert_equal(back_requests, 1);
}

/**
 * @brief Verify that a widget can use all four directions while the user edits it.
 *
 * @details
 * In a spinbox, up and down change a digit, and left and right select another one. Previous and
 * next always change the value, because a product can have only these two.
 *
 * Arrange:
 * - Open "desk/number". Its spinbox has the focus and the value 0. The last one of its three
 *   digits is selected.
 *
 * Act:
 * - Press Enter, up, left, up and up.
 * - Press down and right, then turn the mouse wheel by three steps.
 * - Press Esc.
 *
 * Assert:
 * - The value is 21 after the first keys, and 14 after that.
 * - After Esc, the page is still open, and the spinbox is not edited any more.
 *
 * @see REINS_ACTION_UP
 * @see REINS_ACTION_DOWN
 * @see REINS_ACTION_LEFT
 * @see REINS_ACTION_RIGHT
 * @see REINS_ACTION_NEXT
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_edit_directions)
{
	open_page("desk/number");
	assert_focus(spinbox);

	key(INPUT_KEY_ENTER);
	key(INPUT_KEY_UP);
	key(INPUT_KEY_LEFT);
	key(INPUT_KEY_UP);
	key(INPUT_KEY_UP);
	zassert_equal(spinbox_value(), 21);

	key(INPUT_KEY_DOWN);
	key(INPUT_KEY_RIGHT);
	turn(3);
	zassert_equal(spinbox_value(), 14);

	key(INPUT_KEY_ESC);
	assert_visible("desk/number");
	zassert_false(has_state(spinbox, LV_STATE_EDITED));
}

/**
 * @brief Verify that the focus is restored after going back.
 *
 * @details
 * A page is closed while another one is open, so its widgets are new after going back.
 * Reins remembers the position of the focus.
 *
 * Arrange:
 * - The home page "desk/menu" is open with three buttons, and the focus is visible
 *   on the first one.
 *
 * Act:
 * - Open "desk/list" with the second button.
 * - Open "desk/values" with the tenth button there.
 * - Go back twice.
 *
 * Assert:
 * - The focus is on the tenth button of the list, and this button is in view.
 * - The focus is on the second button of the menu.
 *
 * @see reins_backend::focus_get
 * @see reins_backend::focus_set
 * @see reins_back()
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_restore)
{
	key(INPUT_KEY_DOWN);
	key(INPUT_KEY_ENTER);
	assert_visible("desk/list");
	for (int i = 0; i < 9; i++) {
		key(INPUT_KEY_DOWN);
	}
	key(INPUT_KEY_ENTER);
	assert_visible("desk/values");

	key(INPUT_KEY_ESC);
	assert_visible("desk/list");
	assert_focus(buttons[9]);
	zassert_true(in_view(buttons[9]));

	key(INPUT_KEY_ESC);
	assert_visible("desk/menu");
	assert_focus(buttons[1]);
}

/**
 * @brief Verify that the focus goes to another widget if the old one is not there any more.
 *
 * @details
 * The list can have fewer buttons when it opens again, or its last one is disabled.
 *
 * Arrange:
 * - Open "desk/list", and move the focus to the tenth button.
 *
 * Act:
 * - Open "desk/values" and go back. The list now has 4 buttons.
 * - The same, and the last one is disabled.
 * - The same, and there are no buttons at all. Then press down, Enter and Esc.
 *
 * Assert:
 * - The focus is on the last button.
 * - The focus is on the first button, and not on the disabled one.
 * - Without buttons, down and Enter have no effect, and Esc goes back.
 *
 * @see reins_backend::focus_set
 * @see reins_back()
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_restore_fewer)
{
	open_page("desk/list");
	for (int i = 0; i < 9; i++) {
		key(INPUT_KEY_DOWN);
	}

	key(INPUT_KEY_ENTER);
	list_length = 4;
	key(INPUT_KEY_ESC);
	assert_visible("desk/list");
	assert_focus(buttons[3]);

	/* An element that is disabled in the meantime is skipped. */
	key(INPUT_KEY_ENTER);
	list_disabled_last = true;
	key(INPUT_KEY_ESC);
	assert_visible("desk/list");
	assert_no_focus(buttons[3]);
	assert_focus(buttons[0]);

	/* No elements at all */
	key(INPUT_KEY_ENTER);
	list_length = 0;
	list_disabled_last = false;
	key(INPUT_KEY_ESC);
	assert_visible("desk/list");
	key(INPUT_KEY_DOWN);
	key(INPUT_KEY_ENTER);
	key(INPUT_KEY_ESC);
	assert_visible("desk/menu");
}

/**
 * @brief Verify that the widget with the focus scrolls into view.
 *
 * @details
 * The buttons of "desk/list" begin below the visible part, and not all of them fit on the
 * display.
 *
 * Arrange:
 * - The home page "desk/menu" is open with three buttons, and the focus is visible
 *   on the first one.
 *
 * Act:
 * - Open "desk/list".
 * - Go to the previous button, which is the last one.
 *
 * Assert:
 * - The first button is in view, and the last one is not.
 * - After that, the last button has the focus and is in view.
 *
 * @see REINS_ACTION_PREVIOUS
 * @see reins_open()
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_scroll)
{
	open_page("desk/list");
	zassert_true(in_view(buttons[0]));
	zassert_false(in_view(buttons[MAX_BUTTONS - 1]));

	turn(-1);
	k_sleep(SETTLE);
	assert_focus(buttons[MAX_BUTTONS - 1]);
	zassert_true(in_view(buttons[MAX_BUTTONS - 1]));
}

/**
 * @brief Verify that touch hides the focus, and that the first key only shows it again.
 *
 * @details
 * The theme shows the focus with the state LV_STATE_FOCUS_KEY. A key must not use a
 * widget that the user cannot recognize. Skipped without a touch panel.
 *
 * Arrange:
 * - Open "desk/values", and start editing the slider.
 *
 * Act:
 * - Tap next to the widgets, then press down twice.
 * - Tap the button, then press Enter twice.
 *
 * Assert:
 * - The tap ends editing, and the focus is not visible.
 * - The first key only shows the focus on the slider, the second one moves it.
 * - The tap clicks the button and hides the focus. The first Enter only shows it, the
 *   second one clicks the button.
 *
 * @see REINS_ACTION_PREVIOUS
 * @see REINS_ACTION_NEXT
 * @see REINS_ACTION_SELECT
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_visibility)
{
	if (!has_touch()) {
		ztest_test_skip();
	}

	open_page("desk/values");
	key(INPUT_KEY_ENTER);
	zassert_true(has_state(slider, LV_STATE_EDITED));

	/* Next to the elements */
	tap(container);
	assert_no_focus(slider);
	zassert_false(has_state(slider, LV_STATE_EDITED));

	key(INPUT_KEY_DOWN);
	assert_focus(slider);
	key(INPUT_KEY_DOWN);
	assert_focus(buttons[0]);

	tap(buttons[0]);
	zassert_equal(clicks, 1);
	assert_no_focus(buttons[0]);

	/* Select must not use something that the user cannot recognize. */
	key(INPUT_KEY_ENTER);
	zassert_equal(clicks, 1);
	assert_focus(buttons[0]);
	key(INPUT_KEY_ENTER);
	zassert_equal(clicks, 2);
}

/**
 * @brief Verify that there is never a visible focus with touch only, and that pages start at
 * the top.
 *
 * @details
 * LVGL gives the focus to the first widget of a page and scrolls to it. This would hide the
 * top of "desk/list". Skipped without a touch panel.
 *
 * Arrange:
 * - The home page "desk/menu" is open with three buttons, and the focus is visible
 *   on the first one.
 *
 * Act:
 * - Tap the button for "desk/list", and wait.
 * - Press Esc.
 *
 * Assert:
 * - The list is not scrolled, and the focus is not visible.
 * - Esc goes back at once, and the focus is still not visible.
 *
 * @see reins_open()
 * @see REINS_ACTION_BACK
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_touch_only)
{
	if (!has_touch()) {
		ztest_test_skip();
	}

	tap(buttons[1]);
	assert_visible("desk/list");
	k_sleep(SETTLE);
	lvgl_lock();
	zassert_equal(lv_obj_get_scroll_y(container), 0);
	lvgl_unlock();
	assert_no_focus(buttons[0]);

	/* A key for back does not need the focus. */
	key(INPUT_KEY_ESC);
	assert_visible("desk/menu");
	assert_no_focus(buttons[1]);
}

/**
 * @brief Verify that the old page keeps the focus if the new one does not open.
 *
 * @details
 * The page "desk/broken" creates a button and then returns -EIO.
 *
 * Arrange:
 * - The home page "desk/menu" is open with three buttons, and the focus is visible
 *   on the first one.
 *
 * Act:
 * - Open "desk/broken" with the third button.
 * - Add a button to the menu, go to it and click it.
 *
 * Assert:
 * - The menu is still open, and the focus is on its third button.
 * - The new button belongs to the menu: it gets the focus and one click.
 *
 * @see reins_open()
 * @see reins_page::open
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_broken_page)
{
	key(INPUT_KEY_DOWN);
	key(INPUT_KEY_DOWN);
	key(INPUT_KEY_ENTER);
	assert_visible("desk/menu");
	assert_focus(buttons[2]);

	/* New widgets still belong to the old page. */
	lvgl_lock();
	buttons[3] = add_button("Late", count_clicked, NULL);
	lvgl_unlock();
	key(INPUT_KEY_DOWN);
	assert_focus(buttons[3]);
	key(INPUT_KEY_ENTER);
	zassert_equal(clicks, 1);
}

/**
 * @brief Verify that a page can delete a widget while the user edits it.
 *
 * @details
 * Otherwise the actions would go to a widget that does not exist any more.
 *
 * Arrange:
 * - Open "desk/values", and start editing the slider.
 *
 * Act:
 * - Delete the slider.
 * - Press Enter, then Esc.
 *
 * Assert:
 * - The focus is on the button.
 * - Enter clicks the button once, and Esc goes back.
 *
 * @see REINS_ACTION_SELECT
 * @see REINS_ACTION_BACK
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_delete_while_editing)
{
	open_page("desk/values");
	key(INPUT_KEY_ENTER);
	lvgl_lock();
	lv_obj_delete(slider);
	lvgl_unlock();

	assert_focus(buttons[0]);
	key(INPUT_KEY_ENTER);
	zassert_equal(clicks, 1);
	key(INPUT_KEY_ESC);
	assert_visible("desk/menu");
}

/**
 * @brief Verify that page changes with keys leave no widget memory behind.
 *
 * @details
 * Each page has a group for its focus, which needs widget memory, too. The memory check of
 * the backend writes a warning if some of it is left.
 *
 * Arrange:
 * - The home page "desk/menu" is open with three buttons, and the focus is visible
 *   on the first one.
 * - The number of warnings is 0.
 *
 * Act:
 * - Open "desk/values" with Enter and go back with Esc, 50 times.
 *
 * Assert:
 * - Each key opens the expected page.
 * - There is no warning in the log.
 *
 * @see CONFIG_REINS_BACKEND_LVGL_MEMORY_CHECK
 *
 * @ingroup bridle_reins_focus_tests
 */
ZTEST(reins_focus, test_memory)
{
	for (int i = 0; i < PAGE_CHANGES / 2; i++) {
		key(INPUT_KEY_ENTER);
		assert_visible("desk/values");
		key(INPUT_KEY_ESC);
		assert_visible("desk/menu");
	}

	zassert_equal(atomic_get(&warnings), 0);
}

static void *setup(void)
{
	sync();
	k_sleep(SETTLE);
	/* The focus is visible from the start, unless there is a touch panel. */
	zassert_equal(has_state(buttons[0], LV_STATE_FOCUS_KEY), !has_touch());

	return NULL;
}

ZTEST_SUITE(reins_focus, NULL, setup, before, NULL, NULL);
