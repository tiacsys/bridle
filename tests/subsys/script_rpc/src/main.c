/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/crc.h>
#include <zephyr/ztest.h>

#include <bridle/boot_number.h>
#include <bridle/script/script.h>

#include "common.h"

#define SCRIPT(_id, _name, _text) SCRIPT_DEFINE(_id, _name, _text, sizeof(_text) - 1)

static const char hello_text[] = "params = { count = { 1, min = 1, max = 5 }, label = 'x' }\n"
				 "function main() print(params.count, params.label) end\n";
static const char wait_text[] = "function main() print('main') while true do sleep(0.01) end\nend\n"
				"function teardown() print('teardown') end\n";
/* teardown() takes a long time, but less than its own limit. */
static const char slow_text[] = "function main() print('main') sleep(60) end\n"
				"function teardown() print('teardown') sleep(2) print('end') end\n";
/* A listener keeps main() in this print(), thus it cannot end after a stop. */
static const char blocked_text[] = "function main() print('block') sleep(60) end\n"
				   "function teardown() print('teardown') end\n";

SCRIPT(hello_script, "hello", hello_text);
SCRIPT(wait_script, "wait", wait_text);
SCRIPT(slow_script, "slow", slow_text);
SCRIPT(blocked_script, "blocked", blocked_text);

/* ---- A group of another service ---- */

static atomic_t other_calls;

RPC_GROUP_DEFINE(other, "Another service");

static int change(struct rpc_call *call, const struct rpc_none *params, struct rpc_none *result)
{
	atomic_inc(&other_calls);

	return 0;
}

RPC_METHOD_DEFINE(other, change, RPC_CONTROLS, "Change something", change, RPC_NO_PARAMS,
		  RPC_NO_RESULT);

/* ---- The script engine ---- */

char prints[256];

static void print(const struct script *script, const char *line)
{
	size_t used = strlen(prints);

	snprintf(&prints[used], sizeof(prints) - used, "%s\n", line);
	if (strcmp(line, "block") == 0) {
		k_msleep(3 * CONFIG_SCRIPT_RPC_ABORT_TIMEOUT_MS);
	}
}

SCRIPT_LISTENER_PRINT_DEFINE(test_print, NULL, print, NULL);

/* A slow listener before the one of the RPC, as the record of runs on a slow flash */
static int end_delay_ms;

static void delay_end(const struct script_report *report)
{
	k_msleep(end_delay_ms);
}

SCRIPT_LISTENER_RUN_DEFINE(delay_end_listener, NULL, delay_end);

/* ---- Calls ---- */

static void skip_events(void)
{
	while (read_answer(&one, K_NO_WAIT)) {
	}
}

static void after_call(void)
{
	while (answer.from_device_choice == from_device_event_m_c) {
		zassert_true(read_answer(&one, SOON), "There is no answer");
	}
}

void call_script(const char *method, const struct arg *args, size_t count)
{
	skip_events();
	call_args(&one, "script", method, args, count);
	after_call();
}

void call_other(void)
{
	skip_events();
	call_method(&one, "other", "change");
	after_call();
}

void stay(int milliseconds)
{
	const int step = CONFIG_RPC_ALIVE_INTERVAL_MS / 4;

	for (int passed = 0; passed < milliseconds; passed += step) {
		k_msleep(step);
		skip_events();
		zassert_ok(send_bytes(&one, (const uint8_t[]){0x81, 0x07}, 2));
		zassert_true(read_answer(&one, SOON));
		after_call();
	}
}

static const struct value_r *result_value(const char *field)
{
	const struct field_value_r *value = get_field(field);

	zassert_equal(value->field_value_choice, field_value_value_m_c, "%s has no value", field);

	return &value->field_value_value_m;
}

int64_t result_int(const char *field)
{
	const struct value_r *value = result_value(field);

	zassert_equal(value->value_choice, value_int_c, "%s is not a number", field);

	return value->value_int;
}

bool result_bool(const char *field)
{
	const struct value_r *value = result_value(field);

	zassert_equal(value->value_choice, value_bool_c, "%s is not true or false", field);

	return value->value_bool;
}

const char *result_text(const char *field)
{
	static char text[160];
	const struct value_r *value = result_value(field);

	zassert_equal(value->value_choice, value_tstr_c, "%s is not a text", field);
	snprintf(text, sizeof(text), "%.*s", (int)value->value_tstr.len, value->value_tstr.value);

	return text;
}

bool result_null(const char *field)
{
	return get_field(field)->field_value_choice == field_value_null_m_c;
}

void expect_reason(const char *part)
{
	const struct zcbor_string *reason = &answer.from_device_error_m.error_reason;
	char text[160];

	snprintf(text, sizeof(text), "%.*s", (int)reason->len, reason->value);
	zassert_not_null(strstr(text, part), "The reason is \"%s\"", text);
}

uint32_t start_script(const char *name)
{
	const struct arg arg = {
		.name = "name", .type = ARG_TEXT, .data = name, .size = strlen(name)};

	call_script("start", &arg, 1);
	expect_result();

	return result_int("run");
}

const char *wait_state(uint32_t run)
{
	for (int i = 0; i < 200; i++) {
		CALL("result", INTEGER("run", run));
		expect_result();
		if (!result_null("result")) {
			return result_text("result");
		}
		stay(CONFIG_RPC_ALIVE_INTERVAL_MS / 4);
	}
	zassert_unreachable("The run %u did not end", run);

	return NULL;
}

/* ---- The suite ---- */

static void wait_for_idle(int milliseconds)
{
	for (int passed = 0; script_running() != NULL; passed += 10) {
		zassert_true(passed < milliseconds, "The script did not end");
		k_msleep(10);
	}
}

/* The client says goodbye. */
static void say_bye(void)
{
	skip_events();
	zassert_true(send_bytes(&one, (const uint8_t[]){0x81, 0x08}, 2) <= 0);
}

void new_session(void)
{
	break_connection(&one);
	/* The session of the test before ends. */
	k_msleep(LOST_MS + LOST_MS / 3);
	(void)script_abort();
	wait_for_idle(1000);
	break_connection(&one);
	prints[0] = '\0';
	atomic_clear(&other_calls);
	last_id = 0;
	open_session(&one);
}

static void before_test(void *fixture)
{
	ARG_UNUSED(fixture);

	end_delay_ms = 0;
	new_session();
}

ZTEST_SUITE(script_rpc, NULL, NULL, before_test, NULL, NULL);

ZTEST(script_rpc, test_start_and_result)
{
	uint32_t run;

	CALL("start", TEXT("name", "hello"));
	expect_result();
	run = result_int("run");
	zassert_equal(result_int("boot"), (int64_t)boot_number_get());

	zassert_str_equal(wait_state(run), "done");
	zassert_str_equal(result_text("name"), "hello");
	zassert_true(result_null("error"));
	zassert_str_equal(prints, "1\tx\n");

	CALL_NONE("status");
	zassert_false(result_bool("running"));
	zassert_equal(result_int("run"), run);
	zassert_true(result_null("name"));

	CALL("result", INTEGER("run", run + 1));
	expect_error(RPC_ERROR_NOT_FOUND, "run");
}

ZTEST(script_rpc, test_values)
{
	static const struct arg good[] = {INTEGER("count", 3), TEXT("label", "set 2")};
	static const struct arg large[] = {INTEGER("count", 6)};
	uint32_t run;

	Z_TEST_SKIP_IFNDEF(CONFIG_SCRIPT_PARAMS);

	CALL("start", TEXT("name", "hello"), VALUES("values", good));
	expect_result();
	zassert_str_equal(wait_state(result_int("run")), "done");
	zassert_str_equal(prints, "3\tset 2\n");

	/* The declaration is in the script, so the result says that the values do not fit. */
	CALL("start", TEXT("name", "hello"), VALUES("values", large));
	expect_result();
	run = result_int("run");
	zassert_str_equal(wait_state(run), "refused");
	zassert_not_null(strstr(result_text("error"), "count"));
}

ZTEST(script_rpc, test_start_errors)
{
	uint32_t run;
	char reason[32];

	CALL("start", TEXT("name", "none"));
	expect_error(RPC_ERROR_NOT_FOUND, "name");
	/* A failed start leaves no claim. */
	call_other();
	expect_result();

	run = start_script("wait");
	CALL("start", TEXT("name", "hello"));
	expect_error(RPC_ERROR_BUSY, NULL);
	snprintf(reason, sizeof(reason), "script wait, run %u", run);
	expect_reason(reason);

	/* The failed start did not release the claim of the script. */
	call_other();
	expect_error(RPC_ERROR_BUSY, NULL);
	expect_reason(reason);
}

ZTEST(script_rpc, test_claim)
{
	uint32_t run = start_script("wait");

	/* At once after the answer, before the script runs */
	call_other();
	expect_error(RPC_ERROR_BUSY, NULL);
	CALL_NONE("status");
	expect_result();
	zassert_true(result_bool("running"));
	zassert_str_equal(result_text("name"), "wait");

	CALL("stop", INTEGER("run", run));
	expect_result();
	zassert_str_equal(wait_state(run), "stopped");
	call_other();
	expect_result();
	zassert_equal(atomic_get(&other_calls), 1);
}

/* A script that does not start over the RPC blocks the other groups too. */
ZTEST(script_rpc, test_claim_of_a_local_script)
{
	zassert_ok(script_start(script_find("wait")));
	stay(50);
	call_other();
	expect_error(RPC_ERROR_BUSY, NULL);
	zassert_ok(script_stop());
	stay(50);
	call_other();
	expect_result();
}

/* A stop or an abort with an old number must not end the next script. */
ZTEST(script_rpc, test_late_stop)
{
	uint32_t old = start_script("hello");
	uint32_t run;

	(void)wait_state(old);
	run = start_script("wait");
	CALL("stop", INTEGER("run", old));
	expect_error(RPC_ERROR_NOT_FOUND, "run");
	CALL("abort", INTEGER("run", old));
	expect_error(RPC_ERROR_NOT_FOUND, "run");
	stay(100);
	CALL("result", INTEGER("run", run));
	zassert_true(result_null("result"));

	CALL("abort", INTEGER("run", run));
	expect_result();
	zassert_str_equal(wait_state(run), "aborted");
	zassert_is_null(strstr(prints, "teardown"));
}

ZTEST(script_rpc, test_lost_client)
{
	(void)start_script("wait");
	stay(50);
	break_connection(&one);

	wait_for_idle(LOST_MS + 1000);
	zassert_str_equal(prints, "main\nteardown\n");
}

ZTEST(script_rpc, test_goodbye_before_the_first_line)
{
	(void)start_script("wait");
	say_bye();

	wait_for_idle(500);
	zassert_str_equal(prints, "");
}

ZTEST(script_rpc, test_abort_after_lost_client)
{
	uint32_t run = start_script("blocked");

	stay(50);
	say_bye();
	k_msleep(50);
	break_connection(&one);
	open_session(&one);

	/* main() returns from print() after the time for the abort. */
	zassert_str_equal(wait_state(run), "aborted");
	zassert_str_equal(prints, "block\n");
}

/* The time until the abort does not cut teardown(), which takes longer. */
ZTEST(script_rpc, test_teardown_after_lost_client)
{
	(void)start_script("slow");
	stay(50);
	say_bye();

	wait_for_idle(3000);
	zassert_str_equal(prints, "main\nteardown\nend\n");
}

/* A new client while teardown() of the script of the old one runs */
ZTEST(script_rpc, test_new_client_during_teardown)
{
	uint32_t run = start_script("slow");

	stay(50);
	say_bye();
	k_msleep(50);
	break_connection(&one);
	open_session(&one);

	CALL("start", TEXT("name", "hello"));
	expect_error(RPC_ERROR_BUSY, NULL);
	expect_reason("slow");
	call_other();
	expect_error(RPC_ERROR_BUSY, NULL);
	zassert_str_equal(wait_state(run), "stopped");
	run = start_script("hello");
	zassert_str_equal(wait_state(run), "done");
}

/* A session that ends later does not stop a script of another source. */
ZTEST(script_rpc, test_local_script_continues)
{
	uint32_t run = start_script("hello");

	(void)wait_state(run);
	zassert_ok(script_start(script_find("wait")));
	stay(50);
	say_bye();
	k_msleep(100);
	zassert_not_null(script_running());
	zassert_ok(script_stop());
}

ZTEST(script_rpc, test_list)
{
	bool hello = false;
	int i;

	for (i = 0; i < 10; i++) {
		CALL("list", INTEGER("index", i));
		if (answer.from_device_choice != from_device_result_m_c) {
			break;
		}
		if (strcmp(result_text("name"), "hello") == 0) {
			zassert_false(result_bool("file"));
			hello = true;
		}
	}
	expect_error(RPC_ERROR_NOT_FOUND, "index");
	zassert_true(hello);
	zassert_equal(i, 4);
}

/* "running" is false only when the result is there. */
ZTEST(script_rpc, test_status_and_result)
{
	uint32_t run;

	end_delay_ms = 300;
	run = start_script("hello");
	stay(100);
	zassert_is_null(script_running());
	CALL_NONE("status");
	expect_result();
	zassert_true(result_bool("running"));
	zassert_str_equal(result_text("name"), "hello");
	CALL("result", INTEGER("run", run));
	expect_result();
	zassert_true(result_null("result"));

	stay(400);
	CALL_NONE("status");
	expect_result();
	zassert_false(result_bool("running"));
	CALL("result", INTEGER("run", run));
	expect_result();
	zassert_str_equal(result_text("result"), "done");
}

/* The version tells which text a script has, and which text ran. */
ZTEST(script_rpc, test_version)
{
	uint32_t version = crc32_ieee((const uint8_t *)hello_text, sizeof(hello_text) - 1);
	uint32_t run = start_script("hello");

	(void)wait_state(run);
	CALL("result", INTEGER("run", run));
	expect_result();
	zassert_equal(result_int("version"), version);

	for (int i = 0; i < 10; i++) {
		CALL("list", INTEGER("index", i));
		expect_result();
		if (strcmp(result_text("name"), "hello") == 0) {
			zassert_equal(result_int("size"), sizeof(hello_text) - 1);
			zassert_equal(result_int("version"), version);
			return;
		}
	}
	zassert_unreachable("hello is not in the list");
}

static uint32_t run_hello(void)
{
	uint32_t run = start_script("hello");

	(void)wait_state(run);

	return run;
}

/* A result stays as long as the record of runs has it. Without a record, the last 4 stay. */
ZTEST(script_rpc, test_old_results)
{
	static const struct arg large[] = {INTEGER("count", 6)};
	const char *state = "done";
	uint32_t first;
	uint32_t last;

	if (IS_ENABLED(CONFIG_SCRIPT_PARAMS)) {
		/* The record of runs has its own number for this result. */
		CALL("start", TEXT("name", "hello"), VALUES("values", large));
		expect_result();
		first = result_int("run");
		state = "refused";
		zassert_str_equal(wait_state(first), state);
	} else {
		first = run_hello();
	}
	last = first;

	for (int i = 0; i < 5; i++) {
		last = run_hello();
	}
	CALL("result", INTEGER("run", first));
	if (IS_ENABLED(CONFIG_SCRIPT_LOG)) {
		expect_result();
		zassert_str_equal(result_text("result"), state);
		zassert_str_equal(result_text("name"), "hello");
		for (int i = 0; i < 8; i++) {
			last = run_hello();
		}
		CALL("result", INTEGER("run", first));
	}
	expect_error(RPC_ERROR_BAD_STATE, "run");

	CALL("result", INTEGER("run", last + 1));
	expect_error(RPC_ERROR_NOT_FOUND, "run");
}

/* A method whose description does not fit into a message is not usable. */
ZTEST(script_rpc, test_description)
{
	for (int i = 0; i < 100; i++) {
		static uint8_t message[CONFIG_RPC_MESSAGE_SIZE];

		skip_events();
		zassert_ok(send_bytes(&one, message, make_describe(message, ++last_id, i)));
		zassert_true(read_answer(&one, SOON));
		after_call();
		if (answer.from_device_choice != from_device_description_m_c) {
			break;
		}
	}
	expect_error(RPC_ERROR_NOT_FOUND, NULL);
}
