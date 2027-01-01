/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The presenter of the timer page, with a page in custom_timer.c that only records what the
 * presenter says.
 *
 * Reins runs with the dummy backend, so the page changes and the dialogs are the real ones. The
 * baking time is not: this file defines the functions of the service, and publishes what a test
 * needs.
 */

#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/logging/log_backend.h>
#include <zephyr/logging/log_msg.h>
#include <zephyr/zbus/zbus.h>
#include <zephyr/ztest.h>

#include <bridle/reins/backends/dummy.h>
#include <bridle/reins/reins.h>

#include "custom_timer.h"
#include "oven_app.h"
#include "service/baking.h"

/*
 * The log
 */

/* The last line about the baking time, or "" */
static char baking_time_line[80];

struct line {
	char text[80];
	size_t length;
};

static int add_character(int character, void *ctx)
{
	struct line *line = ctx;

	if (line->length < sizeof(line->text) - 1) {
		line->text[line->length++] = character;
	}

	return character;
}

static void read_line(const struct log_backend *const backend, union log_msg_generic *msg)
{
	struct line line = {0};
	size_t size;

	ARG_UNUSED(backend);

	(void)cbpprintf(add_character, &line, log_msg_get_package(&msg->log, &size));
	if (strncmp(line.text, "Baking time", strlen("Baking time")) == 0) {
		snprintf(baking_time_line, sizeof(baking_time_line), "%s", line.text);
	}
}

static void ignore_panic(const struct log_backend *const backend)
{
	ARG_UNUSED(backend);
}

static const struct log_backend_api line_api = {
	.process = read_line,
	.panic = ignore_panic,
};

LOG_BACKEND_DEFINE(baking_time_backend, line_api, true);

/*
 * The service
 */

/* The minutes of each start, and the number of calls */
static int started;
static int starts;
static int stops;

ZBUS_CHAN_DEFINE(baking_channel, struct baking_status, NULL, NULL, ZBUS_OBSERVERS_EMPTY,
		 ZBUS_MSG_INIT(0));

static void publish(struct baking_status status)
{
	zassert_ok(zbus_chan_pub(&baking_channel, &status, K_SECONDS(1)));
}

void baking_start(int minutes)
{
	started = minutes;
	starts++;
	publish((struct baking_status){.minutes = minutes, .left = minutes});
}

void baking_stop(void)
{
	stops++;
	publish((struct baking_status){0});
}

/*
 * The pages
 */

/*
 * The image has the German texts of the oven, but not its main page and its alarm. These are the
 * texts of the two. The timer page has none of its own, because the German texts also have to
 * link if a product brings this page.
 */
REINS_TEXT_DEFINE(oven_target, "Target %d °C");
REINS_TEXT_DEFINE(oven_left, "%d min left");
REINS_TEXT_DEFINE(alarm_title, "Oven");
REINS_TEXT_PLURAL_DEFINE(alarm_over, "The baking time of one minute is over.",
			 "The baking time of %d minutes is over.");

static int main_open(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

REINS_PAGE_DEFINE(oven, main, &oven_title, struct reins_no_state, .open = main_open);

/*
 * Helpers
 */

static void open_timer(void)
{
	zassert_ok(reins_open("oven/timer", NULL, 0));
	reins_dummy_sync();
}

static void set_minutes(int minutes)
{
	custom_timer_wanted = minutes;
	zassert_true(reins_dummy_action(REINS_ACTION_NEXT));
}

static void press_button(void)
{
	zassert_true(reins_dummy_action(REINS_ACTION_SELECT));
}

static void expect_page(const char *name)
{
	const struct reins_page *visible = reins_dummy_visible();

	zassert_equal_ptr(visible, reins_page_find(name), "On page %s, not on %s",
			  visible != NULL ? visible->name : "-", name);
}

static void expect_button(const char *english)
{
	zassert_not_null(custom_timer_view.button, "The button has no text");
	zassert_str_equal(custom_timer_view.button->english, english);
}

/* The timer page is open, something bakes, and the page asks whether to stop. */
static void ask(void)
{
	const struct reins_dialog_view *question;

	baking_start(30);
	open_timer();
	press_button();
	question = reins_dummy_dialog();
	zassert_not_null(question, "There is no question");
	zassert_equal(question->dialog->kind, REINS_DIALOG_CONFIRM);
	zassert_str_equal(question->dialog->title_id->english, "Stop baking?");
}

static void before(void *fixture)
{
	struct oven *oven = reins_page_find("oven")->app->state;

	ARG_UNUSED(fixture);

	zassert_ok(reins_home());
	reins_dummy_sync();
	publish((struct baking_status){0});
	oven->minutes = 30;
	started = 0;
	starts = 0;
	stops = 0;
	baking_time_line[0] = '\0';
}

/**
 * @brief The view shows the baking time of the app, and each change of the cook
 *
 * The app limits the baking time, and the view shows what the app has made of it. The baking
 * time is still there when the page opens again.
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_timer_presenter, test_minutes)
{
	open_timer();
	zassert_equal(custom_timer_view.minutes, 30);

	set_minutes(45);
	zassert_equal(custom_timer_view.minutes, 45);
	set_minutes(1000);
	zassert_equal(custom_timer_view.minutes, OVEN_MINUTES_MAX);
	set_minutes(0);
	zassert_equal(custom_timer_view.minutes, OVEN_MINUTES_MIN);

	set_minutes(50);
	zassert_ok(reins_back());
	reins_dummy_sync();
	open_timer();
	zassert_equal(custom_timer_view.minutes, 50);
	zassert_equal(starts, 0, "Nobody has pressed the button");
}

/**
 * @brief The view shows the baking time after each step
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_timer_presenter, test_steps)
{
	open_timer();
	zassert_true(reins_dummy_action(REINS_ACTION_RIGHT));
	zassert_equal(custom_timer_view.minutes, 35);
	zassert_true(reins_dummy_action(REINS_ACTION_LEFT));
	zassert_true(reins_dummy_action(REINS_ACTION_LEFT));
	zassert_equal(custom_timer_view.minutes, 25);

	press_button();
	zassert_equal(started, 25);
}

/**
 * @brief The page logs the new baking time once when it closes, but only if it is another one
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_timer_presenter, test_log)
{
	open_timer();
	set_minutes(45);
	set_minutes(50);
	zassert_str_equal(baking_time_line, "", "The cook has not finished yet");
	zassert_true(reins_dummy_action(REINS_ACTION_BACK));
	zassert_str_equal(baking_time_line, "Baking time 50 min");

	baking_time_line[0] = '\0';
	open_timer();
	set_minutes(45);
	set_minutes(50);
	zassert_true(reins_dummy_action(REINS_ACTION_BACK));
	zassert_str_equal(baking_time_line, "", "The baking time is the same as before");
}

/**
 * @brief The button for back leads to the main page, and does not start to bake
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_timer_presenter, test_back)
{
	open_timer();
	zassert_true(reins_dummy_action(REINS_ACTION_PREVIOUS));
	expect_page("oven/main");
	zassert_equal(starts, 0);
}

/**
 * @brief The button says what it does: start, or stop while something bakes
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_timer_presenter, test_button)
{
	open_timer();
	expect_button("Start");

	publish((struct baking_status){.minutes = 30, .left = 1});
	reins_dummy_sync();
	expect_button("Stop");

	publish((struct baking_status){.minutes = 30, .over = true});
	reins_dummy_sync();
	expect_button("Start");
}

/**
 * @brief Start uses the baking time of the cook, and leads back to the main page
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_timer_presenter, test_start)
{
	open_timer();
	set_minutes(45);
	press_button();

	zassert_equal(starts, 1);
	zassert_equal(started, 45);
	zassert_is_null(reins_dummy_dialog(), "There is nothing to ask");
	expect_page("oven/main");
}

/**
 * @brief Stop only asks, and the answer yes stops
 *
 * The page stays open, so the cook sees that the button says start again.
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_timer_presenter, test_stop)
{
	ask();
	zassert_equal(stops, 0, "It has to ask first");

	reins_dummy_dialog_answer(REINS_DIALOG_YES);
	zassert_equal(stops, 1);
	expect_page("oven/timer");
	expect_button("Start");
}

/**
 * @brief The oven bakes on after no, after back and after home, and the page can ask again
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_timer_presenter, test_do_not_stop)
{
	ask();
	reins_dummy_dialog_answer(REINS_DIALOG_NO);
	zassert_is_null(reins_dummy_dialog());

	press_button();
	zassert_not_null(reins_dummy_dialog(), "It does not ask again");
	zassert_true(reins_dummy_action(REINS_ACTION_BACK));
	zassert_is_null(reins_dummy_dialog());
	expect_page("oven/timer");
	expect_button("Stop");

	press_button();
	zassert_not_null(reins_dummy_dialog(), "It does not ask again");
	zassert_ok(reins_home());
	reins_dummy_sync();
	zassert_is_null(reins_dummy_dialog());
	zassert_equal(stops, 0);
}

/**
 * @brief The question closes when the baking time runs out, and nothing stops
 *
 * After that, the button starts again.
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_timer_presenter, test_time_over)
{
	ask();
	publish((struct baking_status){.minutes = 30, .over = true});
	reins_dummy_sync();
	zassert_is_null(reins_dummy_dialog(), "There is nothing to stop any more");
	zassert_equal(stops, 0);
	expect_page("oven/timer");

	press_button();
	zassert_equal(starts, 2);
	expect_page("oven/main");
}

/**
 * @brief The question stays open while the time goes on
 *
 * @ingroup bridle_reins_oven_logic_tests
 */
ZTEST(reins_timer_presenter, test_question_stays)
{
	ask();
	publish((struct baking_status){.minutes = 30, .left = 29});
	reins_dummy_sync();
	zassert_not_null(reins_dummy_dialog());
}

ZTEST_SUITE(reins_timer_presenter, NULL, NULL, before, NULL, NULL);
