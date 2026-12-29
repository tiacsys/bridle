/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/device.h>
#include <zephyr/input/input.h>
#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backend.h>
#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

#include "test_backend.h"

#include <garage/actions.h>

/**
 * @defgroup bridle_reins_input_tests Reins Input Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

/* The test itself reports the events of this device. */
DEVICE_DT_DEFINE(DT_NODELABEL(joystick), NULL, NULL, NULL, NULL, POST_KERNEL,
		 CONFIG_KERNEL_INIT_PRIORITY_DEVICE, NULL);

/* Longer than long-delay-ms in the devicetree */
#define LONG_PRESS K_MSEC(300)

/* Longer than the input thread needs for the events of a test */
#define BUSY K_MSEC(100)

/* The actions that the pages have received, one letter for each */
static char received[64];
static size_t received_len;

static void clear(void)
{
	received_len = 0;
	memset(received, 0, sizeof(received));
}

static char letter(reins_action_t action)
{
	switch (action) {
	case REINS_ACTION_PREVIOUS:
		return 'p';
	case REINS_ACTION_NEXT:
		return 'n';
	case REINS_ACTION_UP:
		return 'u';
	case REINS_ACTION_DOWN:
		return 'v';
	case REINS_ACTION_LEFT:
		return 'l';
	case REINS_ACTION_RIGHT:
		return 'r';
	case REINS_ACTION_SELECT:
		return 's';
	case REINS_ACTION_BACK:
		return 'b';
	case REINS_ACTION_HOME:
		return 'h';
	case GARAGE_ACTION_DOOR:
		return 'd';
	default:
		return '?';
	}
}

static void record(reins_action_t action, bool upper)
{
	if (received_len < sizeof(received) - 1) {
		received[received_len++] = letter(action) - (upper ? 'a' - 'A' : 0);
	}
}

/* The user presses a key while "hall/main" handles select. */
static bool key_in_action;

static void key(uint16_t code);

/* Select opens a dialog on "hall/main", and the user presses back before it is visible. */
static bool key_before_dialog;
static int dialog_answers;

static void dialog_answered(int answer, void *user_data)
{
	ARG_UNUSED(answer);
	ARG_UNUSED(user_data);

	dialog_answers++;
}

static const struct reins_dialog dialog = {.title = "Door", .answered = dialog_answered};

REINS_TEXT_DEFINE(hall_title, "Hall");

static int open_page(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

static bool main_action(struct reins_page_context *ctx, reins_action_t action)
{
	record(action, false);
	if (action == REINS_ACTION_SELECT && key_before_dialog) {
		zassert_true(reins_dialog_open(ctx, &dialog) > 0);
		key(INPUT_KEY_ESC);
		/* The input thread puts the action into the queue. */
		k_sleep(K_MSEC(20));
		return true;
	}
	if (action == REINS_ACTION_SELECT) {
		if (key_in_action) {
			key(INPUT_KEY_PAGEDOWN);
			/* The input thread puts the action into the queue. */
			k_sleep(K_MSEC(20));
		}
		zassert_ok(reins_open("hall/stairs", NULL, 0));
	}

	return true;
}

/* Upper case letters, and it leaves everything to Reins. */
static bool stairs_action(struct reins_page_context *ctx, reins_action_t action)
{
	ARG_UNUSED(ctx);

	record(action, true);

	return false;
}

REINS_APP_DEFINE(hall, &hall_title, "main", struct reins_no_state);
REINS_PAGE_DEFINE(hall, main, &hall_title, struct reins_no_state, .open = open_page,
		  .action = main_action);
REINS_PAGE_DEFINE(hall, stairs, &hall_title, struct reins_no_state, .open = open_page,
		  .action = stairs_action);

/* Wait until the input thread and then the UI thread are done. */
static void sync(void)
{
	k_sleep(K_MSEC(20));
	reins_dummy_sync();
}

static void key(uint16_t code)
{
	zassert_ok(input_report_key(NULL, code, 1, true, K_FOREVER));
	zassert_ok(input_report_key(NULL, code, 0, true, K_FOREVER));
}

static void turn(uint16_t axis, int32_t steps)
{
	zassert_ok(input_report_rel(NULL, axis, steps, true, K_FOREVER));
}

static void push(uint16_t axis, int32_t position)
{
	zassert_ok(input_report_abs(DEVICE_DT_GET(DT_NODELABEL(joystick)), axis, position, true,
				    K_FOREVER));
}

static void assert_visible(const char *name)
{
	zassert_equal_ptr(reins_dummy_visible(), reins_page_find(name), "%s is not open", name);
}

static void busy_handler(struct k_work *work)
{
	ARG_UNUSED(work);

	k_sleep(BUSY);
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	test_backend_transitions(false);
	test_backend_end_transition();
	zassert_ok(reins_home());
	sync();
	assert_visible("hall");
	clear();
	key_in_action = false;
	key_before_dialog = false;
}

/**
 * @brief An action that has waited cannot answer a dialog that appears after it
 *
 * The user has not seen the dialog when they pressed the key, so Reins drops the action.
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_dialog_drops_waiting)
{
	key_before_dialog = true;
	key(INPUT_KEY_ENTER);
	sync();
	zassert_not_null(reins_dummy_dialog(), "the waiting back has cancelled the dialog");
	zassert_equal(dialog_answers, 0);

	/* The next one is meant for the dialog. */
	key(INPUT_KEY_ESC);
	sync();
	zassert_is_null(reins_dummy_dialog());
	zassert_equal(dialog_answers, 1);
}

/**
 * @brief Verify that each key triggers its action once, when it is pressed.
 *
 * @details
 * The devicetree of the test maps the keys. Releasing a key is an input event, too, but
 * has no effect.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs".
 *
 * Act:
 * - Press and release the keys for previous, next, next and back.
 * - Do the same with the four arrow keys.
 * - Report that the key for previous is released, without pressing it.
 *
 * Assert:
 * - The page has received previous, next, next and back, and then up, down, left and
 *   right.
 * - There is no further action after that.
 *
 * @see reins_page::action
 * @see REINS_ACTION_PREVIOUS
 * @see REINS_ACTION_NEXT
 * @see REINS_ACTION_BACK
 * @see REINS_ACTION_UP
 * @see REINS_ACTION_DOWN
 * @see REINS_ACTION_LEFT
 * @see REINS_ACTION_RIGHT
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_keys)
{
	key(INPUT_KEY_PAGEUP);
	key(INPUT_KEY_PAGEDOWN);
	key(INPUT_KEY_PAGEDOWN);
	key(INPUT_KEY_ESC);
	sync();
	zassert_str_equal(received, "pnnb");

	clear();
	key(INPUT_KEY_UP);
	key(INPUT_KEY_DOWN);
	key(INPUT_KEY_LEFT);
	key(INPUT_KEY_RIGHT);
	sync();
	zassert_str_equal(received, "uvlr");

	zassert_ok(input_report_key(NULL, INPUT_KEY_PAGEUP, 0, true, K_FOREVER));
	sync();
	zassert_str_equal(received, "uvlr");
}

/**
 * @brief Verify that input events without a mapping have no effect.
 *
 * @details
 * An event consists of a type and a code. The same code can exist for several
 * types.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs".
 *
 * Act:
 * - Press a key that is not in the devicetree.
 * - Report the code of a mapped key as an absolute axis.
 * - Turn an axis that is not in the devicetree.
 *
 * Assert:
 * - The page has received no action.
 *
 * @see reins_page::action
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_unmapped)
{
	key(INPUT_KEY_Z);
	zassert_ok(input_report_abs(NULL, INPUT_KEY_PAGEUP, 1, true, K_FOREVER));
	zassert_ok(input_report_rel(NULL, INPUT_REL_X, 1, true, K_FOREVER));
	sync();
	zassert_str_equal(received, "");
}

/**
 * @brief Verify that a knob triggers one action for each step, in both directions.
 *
 * @details
 * There are two knobs in the devicetree. The two actions of the second one are the other way
 * round.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs".
 *
 * Act:
 * - Turn the first knob by 3, -2 and 0 steps.
 * - Turn the second knob by 1 and -2 steps.
 *
 * Assert:
 * - The page has received next three times and previous twice.
 * - With the second knob, it is previous once and next twice.
 *
 * @see reins_page::action
 * @see REINS_ACTION_PREVIOUS
 * @see REINS_ACTION_NEXT
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_knob)
{
	turn(INPUT_REL_WHEEL, 3);
	turn(INPUT_REL_WHEEL, -2);
	turn(INPUT_REL_WHEEL, 0);
	sync();
	zassert_str_equal(received, "nnnpp");

	clear();
	turn(INPUT_REL_DIAL, 1);
	turn(INPUT_REL_DIAL, -2);
	sync();
	zassert_str_equal(received, "pnn");
}

/**
 * @brief Verify that an analog joystick triggers one action each time it is pushed.
 *
 * @details
 * The joystick reports its position again and again. In the devicetree, the limits of the
 * first axis are 1000 and 3000, those of the second one -500 and 500.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs".
 *
 * Act:
 * - Push the first axis to the left limit and further, let it go, and push it to the right
 *   limit.
 * - Move it slightly below the right limit and back, as noise would do it.
 * - Push it from one side directly to the other.
 * - Push the second axis up, let it go, and push it down.
 *
 * Assert:
 * - The page has received left and right once each.
 * - There is no action for the noise.
 * - It receives left without a stop at the center.
 * - It receives up and down once each.
 *
 * @see reins_page::action
 * @see REINS_ACTION_UP
 * @see REINS_ACTION_DOWN
 * @see REINS_ACTION_LEFT
 * @see REINS_ACTION_RIGHT
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_joystick)
{
	push(INPUT_ABS_X, 2000);
	push(INPUT_ABS_X, 1001);
	push(INPUT_ABS_X, 1000);
	push(INPUT_ABS_X, 0);
	push(INPUT_ABS_X, 2000);
	push(INPUT_ABS_X, 3000);
	sync();
	zassert_str_equal(received, "lr");

	push(INPUT_ABS_X, 2990);
	push(INPUT_ABS_X, 3010);
	sync();
	zassert_str_equal(received, "lr");

	push(INPUT_ABS_X, 0);
	push(INPUT_ABS_X, 2000);
	sync();
	zassert_str_equal(received, "lrl");

	clear();
	push(INPUT_ABS_Y, -500);
	push(INPUT_ABS_Y, 0);
	push(INPUT_ABS_Y, 600);
	push(INPUT_ABS_Y, 0);
	sync();
	zassert_str_equal(received, "uv");
}

/**
 * @brief Verify that an action after a page change reaches the new page.
 *
 * @details
 * All events arrive before the UI thread handles the first one. "hall/stairs" records
 * upper case letters.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs".
 *
 * Act:
 * - Press Enter, turn the knob by 2 steps, press the keys for back and next, without waiting.
 *
 * Assert:
 * - "hall/main" receives select.
 * - "hall/stairs" receives next twice and back.
 * - "hall/main" is open again and receives the last next.
 *
 * @see reins_page::action
 * @see reins_open()
 * @see reins_back()
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_order)
{
	key(INPUT_KEY_ENTER);
	turn(INPUT_REL_WHEEL, 2);
	key(INPUT_KEY_ESC);
	key(INPUT_KEY_PAGEDOWN);
	sync();
	zassert_str_equal(received, "sNNBn");
	assert_visible("hall");
}

/**
 * @brief Verify the same if the next action arrives before the page asks for the change.
 *
 * @details
 * Then the action is in the work queue before the page change. It must wait nevertheless.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs", which records upper case letters.
 *
 * Act:
 * - Press Enter. While "hall/main" handles select, press the key for next, and only then
 *   open "hall/stairs".
 *
 * Assert:
 * - "hall/main" receives select, and "hall/stairs" receives next.
 *
 * @see reins_page::action
 * @see reins_open()
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_order_early_action)
{
	key_in_action = true;
	key(INPUT_KEY_ENTER);
	k_sleep(BUSY);
	sync();
	zassert_str_equal(received, "sN", "Received %s", received);
	assert_visible("hall/stairs");
}

/**
 * @brief Verify that actions wait for the end of a transition, and that the UI thread rests until
 * then.
 *
 * @details
 * If the actions kept the UI thread busy, it could not draw the transition.
 *
 * Arrange:
 * - The page change takes 100 ms.
 *
 * Act:
 * - Press the key for select, which opens "hall/stairs". Press next twice, one of them during the
 *   transition.
 * - End the transition.
 *
 * Assert:
 * - During the transition, no page gets an action, and Reins submits almost no work.
 * - After it, the new page receives both.
 *
 * @see reins_page::action
 * @see reins_backend::transition_start
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_transition)
{
	int submitted;

	test_backend_transitions(true);
	key(INPUT_KEY_ENTER);
	key(INPUT_KEY_PAGEDOWN);
	k_sleep(K_MSEC(50));
	submitted = test_backend_submitted();
	key(INPUT_KEY_PAGEDOWN);
	k_sleep(K_MSEC(50));
	submitted = test_backend_submitted() - submitted;
	zassert_str_equal(received, "s");
	zassert_true(submitted <= 2, "%d work items", submitted);

	test_backend_end_transition();
	zassert_str_equal(received, "sNN");
}

/**
 * @brief Verify that home opens the home page, and that the page is not asked.
 *
 * @details
 * The user always has to be able to leave a page.
 *
 * Arrange:
 * - Open "hall/stairs" with Enter.
 *
 * Act:
 * - Press Home.
 *
 * Assert:
 * - "hall/main" is open.
 * - No page has received home.
 *
 * @see REINS_ACTION_HOME
 * @see reins_home()
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_home)
{
	key(INPUT_KEY_ENTER);
	sync();
	assert_visible("hall/stairs");

	key(INPUT_KEY_HOME);
	sync();
	zassert_str_equal(received, "s");
	assert_visible("hall");
}

/**
 * @brief Verify that a long and a short press of the same key can be different actions.
 *
 * @details
 * The driver for a long press in Zephyr turns the power key into two other keys. The mapping
 * uses these two, for select and back.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs".
 *
 * Act:
 * - Press the key for a short time.
 * - Press it again, longer than the time in the devicetree, and release it.
 *
 * Assert:
 * - The short press is select, and "hall/stairs" opens.
 * - The long press is back, already before the key is released.
 * - Releasing the key triggers nothing.
 *
 * @see reins_page::action
 * @see REINS_ACTION_SELECT
 * @see REINS_ACTION_BACK
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_long_press)
{
	key(INPUT_KEY_POWER);
	sync();
	zassert_str_equal(received, "s");
	assert_visible("hall/stairs");

	zassert_ok(input_report_key(NULL, INPUT_KEY_POWER, 1, true, K_FOREVER));
	k_sleep(LONG_PRESS);
	assert_visible("hall");
	zassert_ok(input_report_key(NULL, INPUT_KEY_POWER, 0, true, K_FOREVER));
	sync();
	zassert_str_equal(received, "sB");
}

/**
 * @brief Verify that a mapping for one device ignores the same key of other devices.
 *
 * @details
 * The mapping of this key has the property input.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs".
 *
 * Act:
 * - Press the key without naming a device.
 *
 * Assert:
 * - The page has received no action.
 *
 * @see reins_page::action
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_other_device)
{
	key(INPUT_KEY_BACK);
	sync();
	zassert_str_equal(received, "");
}

/**
 * @brief Verify that an action of another Zephyr module reaches the visible page.
 *
 * @details
 * The module garage defines the action and its code for the devicetree.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs".
 *
 * Act:
 * - Press the key for the action, open "hall/stairs" with Enter, and press the key again.
 *
 * Assert:
 * - Both pages have received the action once.
 * - "hall/stairs" is open, because Reins itself does nothing with the action.
 *
 * @see reins_page::action
 * @see REINS_ACTION_DEFINE()
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_product_action)
{
	key(INPUT_KEY_G);
	key(INPUT_KEY_ENTER);
	key(INPUT_KEY_G);
	sync();
	zassert_str_equal(received, "dsD");
	assert_visible("hall/stairs");
}

/**
 * @brief Verify that Reins still works after there were too many actions at once.
 *
 * @details
 * The actions wait in a queue of the size CONFIG_REINS_INPUT_QUEUE_SIZE.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs".
 *
 * Act:
 * - Turn the knob by ten times as many steps as fit into the queue.
 * - Press the key for previous.
 *
 * Assert:
 * - The page has received at least as many actions as fit into the queue.
 * - It also receives previous.
 *
 * @see reins_page::action
 * @see CONFIG_REINS_INPUT_QUEUE_SIZE
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_too_many)
{
	turn(INPUT_REL_WHEEL, 10 * CONFIG_REINS_INPUT_QUEUE_SIZE);
	sync();
	zassert_true(received_len >= CONFIG_REINS_INPUT_QUEUE_SIZE);

	clear();
	key(INPUT_KEY_PAGEUP);
	sync();
	zassert_str_equal(received, "p");
}

/**
 * @brief Verify that an event with far too many steps does not block the input thread.
 *
 * @details
 * A driver with an error can report any number. Without a limit, Reins would try to pass on two
 * billion steps.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs".
 *
 * Act:
 * - Report the largest and the smallest number that is possible as steps of the knob.
 * - Press the key for back.
 *
 * Assert:
 * - The page has received some steps, but not more than two times the size of the queue.
 * - It also receives back.
 *
 * @see reins_page::action
 * @see CONFIG_REINS_INPUT_QUEUE_SIZE
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_huge_steps)
{
	turn(INPUT_REL_WHEEL, INT32_MAX);
	turn(INPUT_REL_WHEEL, INT32_MIN);
	sync();
	zassert_between_inclusive(received_len, 1, 2 * CONFIG_REINS_INPUT_QUEUE_SIZE);

	clear();
	key(INPUT_KEY_ESC);
	sync();
	zassert_str_equal(received, "b");
}

/**
 * @brief Verify that only movement is dropped if there are too many actions.
 *
 * @details
 * It is easy to turn a knob again, but nobody expects that back has no effect.
 *
 * Arrange:
 * - The home page "hall/main" is open. It records each action as a letter and handles
 *   it. Select also opens "hall/stairs", which records upper case letters.
 * - The UI thread is busy, so all actions have to wait.
 *
 * Act:
 * - Turn the knob by more steps than fit into the queue.
 * - Press the keys for select, the action of the garage and back.
 * - Turn the knob by one more step.
 *
 * Assert:
 * - The three keys arrive in this order, each one in place of a step.
 * - The last step is dropped.
 *
 * @see reins_page::action
 * @see CONFIG_REINS_INPUT_QUEUE_SIZE
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_only_movement_dropped)
{
	static K_WORK_DEFINE(busy, busy_handler);
	char expected[CONFIG_REINS_INPUT_QUEUE_SIZE + 1] = {0};

	memset(expected, 'n', CONFIG_REINS_INPUT_QUEUE_SIZE - 3);
	strcat(expected, "sDB");

	zassert_true(k_work_submit_to_queue(reins_backend.work_queue(), &busy) >= 0);
	turn(INPUT_REL_WHEEL, CONFIG_REINS_INPUT_QUEUE_SIZE + 5);
	key(INPUT_KEY_ENTER);
	key(INPUT_KEY_G);
	key(INPUT_KEY_ESC);
	turn(INPUT_REL_WHEEL, 1);
	k_sleep(BUSY);
	sync();
	zassert_str_equal(received, expected, "Received %s", received);
	assert_visible("hall");
}

/**
 * @brief Verify that each action has a name.
 *
 * @details
 * The names are for the log. They come from the definitions of the actions.
 *
 * Arrange:
 * - The image contains the actions of Reins and one of the module garage.
 *
 * Act:
 * - Get the name of each action, and of two codes that no action uses.
 *
 * Assert:
 * - Each action has the name from its definition.
 * - The result for the unknown codes is NULL.
 *
 * @see reins_action_name()
 * @see REINS_ACTION_DEFINE()
 *
 * @ingroup bridle_reins_input_tests
 */
ZTEST(reins_input, test_names)
{
	zassert_str_equal(reins_action_name(REINS_ACTION_PREVIOUS), "previous");
	zassert_str_equal(reins_action_name(REINS_ACTION_NEXT), "next");
	zassert_str_equal(reins_action_name(REINS_ACTION_UP), "up");
	zassert_str_equal(reins_action_name(REINS_ACTION_DOWN), "down");
	zassert_str_equal(reins_action_name(REINS_ACTION_LEFT), "left");
	zassert_str_equal(reins_action_name(REINS_ACTION_RIGHT), "right");
	zassert_str_equal(reins_action_name(REINS_ACTION_SELECT), "select");
	zassert_str_equal(reins_action_name(REINS_ACTION_BACK), "back");
	zassert_str_equal(reins_action_name(REINS_ACTION_HOME), "home");
	zassert_str_equal(reins_action_name(GARAGE_ACTION_DOOR), "garage_door");
	zassert_is_null(reins_action_name(0));
	zassert_is_null(reins_action_name(REINS_ACTION_PRODUCT + 1));
}

ZTEST_SUITE(reins_input, NULL, NULL, before, NULL, NULL);
