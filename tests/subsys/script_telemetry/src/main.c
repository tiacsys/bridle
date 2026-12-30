/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <bridle/script/script.h>
#include <bridle/telemetry/telemetry.h>

#include <telemetry_decode.h>

static struct telemetry_reader reader;
static struct message_r message;
static uint8_t buffer[CONFIG_TELEMETRY_MESSAGE_SIZE];

/* The last event */
static const struct event *const event = &message.message_event_m;

static struct script_report report;
static K_SEM_DEFINE(end_sem, 0, 1);

static void ended(const struct script_report *r)
{
	report = *r;
	k_sem_give(&end_sem);
}

/* The linker sorts the listeners by name: this one comes after the telemetry. */
SCRIPT_LISTENER_DEFINE(z_test_listener, NULL, ended);

static void start(const char *text)
{
	static struct script script = {.name = "test"};

	script.text = text;
	script.size = strlen(text);
	zassert_ok(script_start(&script));
}

static void run(const char *text)
{
	start(text);
	zassert_ok(k_sem_take(&end_sem, K_SECONDS(10)));
}

static bool same(const struct zcbor_string *string, const char *text)
{
	return string->len == strlen(text) && memcmp(string->value, text, string->len) == 0;
}

static int read_message(void)
{
	int size = telemetry_read(&reader, buffer, sizeof(buffer), K_NO_WAIT);

	if (size > 0) {
		zassert_ok(cbor_decode_message(buffer, size, &message, NULL));
	}

	return size;
}

/* Read an event of the script engine, and return its time. */
static uint64_t next(const char *kind)
{
	zassert_true(read_message() > 0, "no event for %s", kind);
	zassert_equal(message.message_choice, message_event_m_c);
	zassert_true(same(&event->event_source, "script"));
	zassert_true(same(&event->event_kind, kind), "%.*s is not %s", (int)event->event_kind.len,
		     (const char *)event->event_kind.value, kind);

	return event->event_at;
}

static uint64_t next_null(const char *kind)
{
	uint64_t at = next(kind);

	zassert_equal(event->event_value_choice, event_value_null_m_c);

	return at;
}

static uint64_t next_text(const char *kind, const char *text)
{
	uint64_t at = next(kind);

	zassert_equal(event->event_value_choice, event_value_tstr_c);
	zassert_true(same(&event->event_value_tstr, text), "\"%.*s\" is not \"%s\"",
		     (int)event->event_value_tstr.len, (const char *)event->event_value_tstr.value,
		     text);

	return at;
}

static int64_t next_run(void)
{
	(void)next("run");
	zassert_equal(event->event_value_choice, event_value_int_c);

	return event->event_value_int;
}

static void expect_nothing(void)
{
	zassert_equal(read_message(), -EAGAIN);
}

ZTEST(script_telemetry, test_run)
{
	uint64_t begin = telemetry_now();
	uint64_t times[4];
	int64_t number;

	run("print('a', 1) sleep(0.1) print('b')");
	next_null("end");
	number = next_run();
	zassert_equal(event->event_at, times[0] = next_text("start", "test"));
	times[1] = next_text("print", "a\t1");
	times[2] = next_text("print", "b");
	zassert_equal(next_null("start"), k_ticks_to_us_floor64(report.end_ticks));
	times[3] = next_text("end", "done");
	expect_nothing();

	zassert_between_inclusive(times[0], begin, times[1]);
	zassert_between_inclusive(times[2] - times[1], 100000, 120000);
	zassert_between_inclusive(times[3], times[2], telemetry_now());

	run("print('c')");
	next_null("end");
	zassert_equal(next_run(), number + 1);
}

/* The next run removes the error, so that the same error is an event again. */
ZTEST(script_telemetry, test_error)
{
	run("error('bad')");
	next_null("end");
	(void)next_run();
	next_text("start", "test");
	next_null("start");
	next_text("error", "test:1: bad");
	next_text("end", "failed");

	run("error('bad')");
	next_null("end");
	next_null("error");
	(void)next_run();
	next_text("start", "test");
	next_null("start");
	next_text("error", "test:1: bad");
	next_text("end", "failed");

	run("");
	next_null("end");
	next_null("error");
	(void)next_run();
	next_text("start", "test");
	next_null("start");
	next_text("end", "done");
	expect_nothing();
}

/* The reader does not read during the run. The end must arrive in any case. */
ZTEST(script_telemetry, test_many_prints)
{
	uint32_t duration_ms;
	int prints = 0;
	int states = 0;
	int lost = 0;

	telemetry_close(&reader);
	run("for i = 1, 1000 do print(i) end error('bad')");
	duration_ms = report.duration_ms;

	zassert_ok(telemetry_open(&reader));
	zassert_true(read_message() > 0);
	run("for i = 1, 1000 do print(i) end error('bad')");
	TC_PRINT("%u ms without a reader, %u ms with one\n", duration_ms, report.duration_ms);
	next_null("end");
	next_null("error");
	(void)next_run();
	next_text("start", "test");

	while (true) {
		zassert_true(read_message() > 0);
		if (message.message_choice == message_lost_m_c) {
			zassert_equal(message.message_lost_m.lost_group_choice,
				      lost_group_null_m_c);
			lost += message.message_lost_m.lost_count;
			continue;
		}
		if (!same(&event->event_kind, "print")) {
			break;
		}
		prints++;
	}
	zassert_true(prints > 0 && lost > 0, "%d %d", prints, lost);
	/* The lost changes of the states count too. */
	zassert_between_inclusive(prints + lost, 1000, 1003);

	/* These states changed at the same time, so they can come in any order. */
	do {
		zassert_equal(message.message_choice, message_event_m_c);
		zassert_equal(event->event_at, k_ticks_to_us_floor64(report.end_ticks));
		if (same(&event->event_kind, "start")) {
			zassert_equal(event->event_value_choice, event_value_null_m_c);
			states |= BIT(0);
		} else if (same(&event->event_kind, "error")) {
			zassert_true(same(&event->event_value_tstr, "test:1: bad"));
			states |= BIT(1);
		} else if (same(&event->event_kind, "end")) {
			zassert_true(same(&event->event_value_tstr, "failed"));
			states |= BIT(2);
		}
	} while (read_message() > 0);
	zassert_equal(states, BIT_MASK(3));
}

/* The prints of the first run fill the buffer. The second run must be visible in any case. */
ZTEST(script_telemetry, test_run_after_many_prints)
{
	static const char *const kinds[] = {"end", "run", "start", "start", "end"};
	int64_t numbers[2] = {0};
	int changes = 0;

	run("for i = 1, 1000 do print(i) end");
	run("print('b')");
	while (read_message() > 0) {
		if (message.message_choice != message_event_m_c ||
		    same(&event->event_kind, "print")) {
			continue;
		}
		zassert_true(changes < 2 * ARRAY_SIZE(kinds));
		zassert_true(same(&event->event_kind, kinds[changes % ARRAY_SIZE(kinds)]),
			     "change %d is %.*s", changes, (int)event->event_kind.len,
			     (const char *)event->event_kind.value);
		if (same(&event->event_kind, "run")) {
			numbers[changes / ARRAY_SIZE(kinds)] = event->event_value_int;
		}
		changes++;
	}
	zassert_equal(changes, 2 * ARRAY_SIZE(kinds), "%d changes", changes);
	zassert_equal(numbers[1], numbers[0] + 1);
}

ZTEST(script_telemetry, test_texts)
{
	run("print(('x'):rep(40)) print('a\\xff') print('5 °C') print()");
	next_null("end");
	(void)next_run();
	next_text("start", "test");
	next_text("print", "xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx");
	next_text("print", "a?");
	next_text("print", "5 °C");
	next_text("print", "");
	next_null("start");
	next_text("end", "done");
}

static void console(const char *text)
{
	ARG_UNUSED(text);
}

static void type(const char *input)
{
	script_repl_input((const uint8_t *)input, strlen(input));
	k_msleep(100);
}

ZTEST(script_telemetry, test_prompt)
{
	zassert_ok(script_repl_start(NULL, console));
	k_msleep(100);
	type("print('a')\r");
	/* The prompt shows a result and an error, but nobody called print(). */
	type("1 + 1\r");
	type("error('bad')\r");
	type("\x04");
	zassert_ok(k_sem_take(&end_sem, K_SECONDS(1)));
	next_null("end");
	(void)next_run();
	next_text("prompt", "repl");
	next_text("print", "a");
	next_null("prompt");
	next_text("end", "done");
	expect_nothing();
}

static void expect_end(int (*end)(void), const char *kind, bool teardown, const char *result)
{
	k_msleep(50);
	zassert_ok(end());
	zassert_ok(k_sem_take(&end_sem, K_SECONDS(1)));
	if (teardown) {
		next_text("print", "teardown");
	}
	next_null(kind);
	next_text("end", result);
	expect_nothing();
}

ZTEST(script_telemetry, test_stop_and_abort)
{
	static const char text[] = "function teardown() print('teardown') end\n"
				   "print('ready') while true do end";

	for (int with_abort = 0; with_abort < 2; with_abort++) {
		start(text);
		k_msleep(50);
		next_null("end");
		(void)next_run();
		next_text("start", "test");
		next_text("print", "ready");
		expect_end(with_abort ? script_abort : script_stop, "start", !with_abort,
			   with_abort ? "aborted" : "stopped");
	}
}

ZTEST(script_telemetry, test_stop_and_abort_of_the_prompt)
{
	for (int with_abort = 0; with_abort < 2; with_abort++) {
		zassert_ok(script_repl_start(NULL, console));
		k_msleep(100);
		type("function teardown() print('teardown') end\r");
		next_null("end");
		(void)next_run();
		next_text("prompt", "repl");
		expect_end(with_abort ? script_abort : script_stop, "prompt", !with_abort,
			   with_abort ? "aborted" : "stopped");
	}
}

/* The values of a run come as one event for each parameter, and as one state. */
ZTEST(script_telemetry, test_params)
{
	static const char text[] = "params = { n = 1, s = 'x' } function main() print('p') end";

	for (int i = 0; i < 2; i++) {
		run(text);
		next_null("end");
		if (i > 0) {
			next_null("params");
		}
		(void)next_run();
		next_text("start", "test");
		next_text("param", "n=1");
		next_text("param", "s=\"x\"");
		next_text("params", "n=1 s=\"x\"");
		next_text("print", "p");
		next_null("start");
		next_text("end", "done");
		expect_nothing();
	}

	/* A text that is too long ends with "...", without the closing quote. */
	run("params = { s = ('x'):rep(40) } function main() end");
	next_null("end");
	next_null("params");
	(void)next_run();
	next_text("start", "test");
	next_text("param", "s=\"xxxxxxxxxxxxxxxxxxxxxxxxxx...");
	next_text("params", "s=\"xxxxxxxxxxxxxxxxxxxxxxxxxx...");
	next_null("start");
	next_text("end", "done");

	/* A run without parameters removes the values. */
	run("");
	next_null("end");
	next_null("params");
	(void)next_run();
	next_text("start", "test");
	next_null("start");
	next_text("end", "done");
	expect_nothing();
}

/* The first message says that a script runs since this time. */
ZTEST(script_telemetry, test_reader_during_a_run)
{
	const struct hello *hello = &message.message_hello_m;
	int found = 0;

	telemetry_close(&reader);
	start("params = { n = 2 } function main() sleep(0.2) print('late') end");
	k_msleep(100);
	zassert_ok(telemetry_open(&reader));
	zassert_true(read_message() > 0);
	zassert_equal(message.message_choice, message_hello_m_c);
	for (size_t i = 0; i < hello->map_states_event_m_count; i++) {
		const struct event *state = &hello->map_states_event_m[i];

		zassert_true(same(&state->event_source, "script"));
		if (same(&state->event_kind, "run")) {
			zassert_equal(state->event_value_choice, event_value_int_c);
			zassert_true(state->event_at < hello->map_now);
			found++;
		} else if (same(&state->event_kind, "start")) {
			zassert_equal(state->event_value_choice, event_value_tstr_c);
			zassert_true(same(&state->event_value_tstr, "test"));
			found++;
		} else if (same(&state->event_kind, "params")) {
			zassert_equal(state->event_value_choice, event_value_tstr_c);
			zassert_true(same(&state->event_value_tstr, "n=2"));
			found++;
		} else if (same(&state->event_kind, "end")) {
			zassert_equal(state->event_value_choice, event_value_null_m_c);
			found++;
		}
	}
	zassert_equal(found, 4);
	zassert_ok(k_sem_take(&end_sem, K_SECONDS(1)));
	next_text("print", "late");
	next_null("start");
	next_text("end", "done");
}

/* Each test starts after a run that was successful. */
static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	k_sem_reset(&end_sem);
	run("");
	zassert_ok(telemetry_open(&reader));
	zassert_true(read_message() > 0);
	zassert_equal(message.message_choice, message_hello_m_c);
}

static void after(void *fixture)
{
	ARG_UNUSED(fixture);

	telemetry_close(&reader);
	if (script_abort() == 0) {
		k_sem_take(&end_sem, K_SECONDS(5));
	}
}

ZTEST_SUITE(script_telemetry, NULL, NULL, before, after, NULL);

/* The events of the parameters come at the start. Many lines of print() must not push them out. */
ZTEST(script_telemetry, test_params_after_many_lines)
{
	int values = 0;
	bool lost = false;

	run("for i = 1, 200 do print(i) end params = { a = 1, b = 2 } function main() end");
	while (read_message() > 0) {
		if (message.message_choice != message_event_m_c) {
			lost = true;
		} else if (same(&event->event_kind, "param")) {
			values++;
		}
	}
	zassert_true(lost, "the lines did not fill the buffer");
	zassert_equal(values, 2, "%d", values);
}
