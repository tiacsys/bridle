/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <limits.h>
#include <string.h>

#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/gpio/gpio_emul.h>
#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_dummy.h>
#include <zephyr/ztest.h>

#include <bridle/script/script.h>

#include "led.h"

static const struct gpio_dt_spec led = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios);

static K_SEM_DEFINE(ended_sem, 0, 1);
static enum script_result result;
static uint32_t duration_ms;
static char message[CONFIG_SCRIPT_MESSAGE_SIZE];

/* The number of calls of the pin that fail */
static int pin_failures;
/* The next call of the pin takes this time */
static int pin_delay_ms;

/* Takes the place of gpio_pin_set_dt() in led.c */
int test_pin_set_dt(const struct gpio_dt_spec *spec, int value)
{
	int delay = pin_delay_ms;

	pin_delay_ms = 0;
	if (delay > 0) {
		k_msleep(delay);
	}
	if (pin_failures > 0) {
		pin_failures--;
		return -EIO;
	}

	return gpio_pin_set_dt(spec, value);
}

static void ended(const struct script_report *report)
{
	result = report->result;
	duration_ms = report->duration_ms;
	strcpy(message, report->message);
	k_sem_give(&ended_sem);
}

SCRIPT_LISTENER_DEFINE(test_listener, NULL, ended);

static int pin(void)
{
	return gpio_emul_output_get(led.port, led.pin);
}

/* Count how often the LED goes on during the time */
static int count_flashes(int time_ms)
{
	int flashes = pin();
	int last = flashes;

	for (int64_t end = k_uptime_get() + time_ms; k_uptime_get() < end;) {
		int now;

		k_msleep(10);
		now = pin();
		flashes += now > last;
		last = now;
	}

	return flashes;
}

static bool finished(void)
{
	struct led_state state;

	led_get_state(&state);

	return state.finished;
}

static void command(const char *line, int rc)
{
	const struct shell *sh = shell_backend_dummy_get_ptr();

	WAIT_FOR(shell_ready(sh), 1000000, k_msleep(1));
	zassert_equal(shell_execute_cmd(sh, line), rc, "%s", line);
}

static void start(const struct script *script)
{
	zassert_not_null(script);
	k_sem_reset(&ended_sem);
	zassert_ok(script_start(script));
}

static void start_text(const char *text)
{
	static struct script script = {.name = "test"};

	script.text = text;
	script.size = strlen(text);
	start(&script);
}

static void expect_end(enum script_result expected)
{
	zassert_ok(k_sem_take(&ended_sem, K_SECONDS(20)));
	zassert_equal(result, expected, "%s", message);
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	pin_failures = 0;
	pin_delay_ms = 0;
	zassert_ok(led_set(false));
}

ZTEST_SUITE(sample_led, NULL, NULL, before, NULL, NULL);

ZTEST(sample_led, test_shell_on_off)
{
	command("led on", 0);
	zassert_equal(pin(), 1);
	command("led off", 0);
	zassert_equal(pin(), 0);
}

ZTEST(sample_led, test_shell_blink)
{
	command("led blink 3 100", 0);
	zassert_equal(pin(), 1, "the command must change the state before it returns");
	zassert_false(finished());
	zassert_equal(count_flashes(500), 3);
	zassert_equal(pin(), 0);
	zassert_true(finished());
}

ZTEST(sample_led, test_shell_off_ends_blinking)
{
	command("led blink 100 100", 0);
	k_msleep(120);
	command("led off", 0);
	zassert_true(finished());
	zassert_equal(count_flashes(300), 0);
}

ZTEST(sample_led, test_new_blinking_replaces)
{
	command("led blink 100 100", 0);
	k_msleep(120);
	command("led blink 2 100", 0);
	zassert_equal(count_flashes(500), 2);
	zassert_true(finished());
}

ZTEST(sample_led, test_shell_arguments)
{
	static const char *const invalid[] = {
		"led blink 0 100",          "led blink 101 100", "led blink -1 100",
		"led blink x 100",          "led blink 1 19",    "led blink 1 10001",
		"led blink 4294967297 100", "led blink 1 1s",
	};

	for (size_t i = 0; i < ARRAY_SIZE(invalid); i++) {
		command(invalid[i], -EINVAL);
		zassert_equal(pin(), 0, "%s", invalid[i]);
		zassert_true(finished(), "%s", invalid[i]);
	}

	command("led blink 1", -EINVAL);
	command("led blink 1 100 2", -EINVAL);
	command("led on 1", -EINVAL);
	zassert_equal(pin(), 0);
}

ZTEST(sample_led, test_script_blink)
{
	start(script_find("blink"));
	k_msleep(10);
	zassert_equal(count_flashes(2500), 5);
	expect_end(SCRIPT_DONE);
	zassert_equal(pin(), 0);
}

ZTEST(sample_led, test_script_stop_switches_off)
{
	start(script_find("blink"));
	k_msleep(100);
	zassert_equal(pin(), 1);
	zassert_ok(script_stop());
	expect_end(SCRIPT_STOPPED);
	zassert_equal(pin(), 0);
	zassert_equal(count_flashes(500), 0);
}

ZTEST(sample_led, test_script_state)
{
	/* A command changes the state before it returns. */
	start_text("led.on() assert(led.is_on())\n"
		   "led.off() assert(not led.is_on())\n"
		   "led.blink(1, 0.1) assert(led.is_on() and not led.finished())\n"
		   "led.on() assert(led.finished())\n");
	expect_end(SCRIPT_DONE);
	zassert_equal(pin(), 1);
}

ZTEST(sample_led, test_script_wait_for_blinking)
{
	start_text("led.blink(1, 0.2)\n"
		   "wait_until(led.finished, {timeout = 3})\n");
	expect_end(SCRIPT_DONE);
	zassert_within(duration_ms, 200, 100, "the service did not report the end");
}

ZTEST(sample_led, test_script_wait_for_shell)
{
	start_text("wait_until(led.is_on, {timeout = 3})\n");
	k_msleep(100);
	command("led on", 0);
	expect_end(SCRIPT_DONE);
	zassert_within(duration_ms, 100, 100, "the service did not report the change");
}

ZTEST(sample_led, test_script_arguments)
{
	static const char *const invalid[][2] = {
		{"led.blink()", "bad argument #1 to 'blink' (number expected"},
		{"led.blink(1)", "bad argument #2 to 'blink' (number expected"},
		{"led.blink('a', 1)", "bad argument #1 to 'blink' (number expected"},
		{"led.blink(1.5, 1)", "bad argument #1 to 'blink' (number has no integer"},
		{"led.blink(0, 1)", "bad argument #1 to 'blink' (the count must be 1 to 100)"},
		{"led.blink(101, 1)", "bad argument #1 to 'blink' (the count"},
		{"led.blink(4294967297, 1)", "bad argument #1 to 'blink'"},
		{"led.blink(1, 0.01)", "bad argument #2 to 'blink' (the period must be 0.02 to"},
		{"led.blink(1, 11)", "bad argument #2 to 'blink' (the period"},
		{"led.blink(1, 0/0)", "bad argument #2 to 'blink' (the period"},
		{"led.blink(1, 1e30)", "bad argument #2 to 'blink' (the period"},
		{"led.blink(1, 1, 1)", "bad argument #3 to 'blink' (too many arguments)"},
		{"led.on(1)", "bad argument #1 to 'on' (too many arguments)"},
		{"led.off(1)", "bad argument #1 to 'off' (too many arguments)"},
		{"led.is_on(1)", "bad argument #1 to 'is_on' (too many arguments)"},
		{"led.finished(1)", "bad argument #1 to 'finished' (too many arguments)"},
	};

	for (size_t i = 0; i < ARRAY_SIZE(invalid); i++) {
		start_text(invalid[i][0]);
		expect_end(SCRIPT_FAILED);
		zassert_true(strncmp(message, "test:1: ", 8) == 0, "%s", message);
		zassert_not_null(strstr(message, invalid[i][1]), "%s: %s", invalid[i][0], message);
		zassert_equal(pin(), 0, "%s", invalid[i][0]);
		zassert_true(finished(), "%s", invalid[i][0]);
	}
}

ZTEST(sample_led, test_script_period_limits)
{
	start_text("led.blink(1, 0.02) led.blink(100, 10) led.off()\n");
	expect_end(SCRIPT_DONE);
}

ZTEST(sample_led, test_fault_in_command)
{
	pin_failures = INT_MAX;
	command("led on", -EIO);
	start_text("led.blink(1, 0.1)\n");
	expect_end(SCRIPT_FAILED);
	zassert_not_null(strstr(message, "test:1: the LED does not work (error -5)"), "%s",
			 message);
}

ZTEST(sample_led, test_fault_while_blinking)
{
	start_text("led.blink(3, 0.2)\n"
		   "wait_until(led.finished, {timeout = 3})\n");
	k_msleep(50);
	pin_failures = INT_MAX;
	expect_end(SCRIPT_FAILED);
	zassert_not_null(strstr(message, "the LED does not work (error -5)"), "%s", message);
	zassert_true(duration_ms < 1000, "the service did not report the fault");

	/* The fault stays visible until the next command. */
	command("led status", -EIO);
	pin_failures = 0;
	start_text("assert(not pcall(led.is_on)) assert(not pcall(led.finished))\n"
		   "led.off() assert(led.finished() and not led.is_on())\n");
	expect_end(SCRIPT_DONE);
}

ZTEST(sample_led, test_fault_ends_blinking)
{
	command("led blink 3 200", 0);
	k_msleep(50);
	/* Only the next step fails. */
	pin_failures = 1;
	zassert_equal(count_flashes(800), 1, "the blinking continued after a fault");
	zassert_equal(pin(), 1);
	zassert_true(finished());
	command("led status", -EIO);
}

ZTEST(sample_led, test_step_of_old_blinking)
{
	zassert_ok(led_blink(3, 100));
	/* The new command holds the lock while a step of the old blinking is due. */
	pin_delay_ms = 100;
	zassert_ok(led_blink(1, 200));
	/* Let that step run. */
	k_msleep(10);
	zassert_equal(pin(), 1, "a step of the old blinking changed the new one");
	zassert_false(finished());
}
