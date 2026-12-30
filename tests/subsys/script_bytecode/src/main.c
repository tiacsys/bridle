/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>

#include "common.h"

char output[64];
char message[CONFIG_SCRIPT_MESSAGE_SIZE];
int64_t report_time;
static enum script_result result;
static K_SEM_DEFINE(end, 0, 1);

static void on_output(const struct script *script, const char *line)
{
	size_t used = strlen(output);

	ARG_UNUSED(script);

	snprintf(&output[used], sizeof(output) - used, "%s\n", line);
}

static void on_end(const struct script_report *report)
{
	result = report->result;
	report_time = k_uptime_get();
	snprintf(message, sizeof(message), "%s", report->message);
	k_sem_give(&end);
}

SCRIPT_LISTENER_DEFINE(test_listener, on_output, on_end);

enum script_result wait_end(void)
{
	zassert_ok(k_sem_take(&end, K_SECONDS(10)), "the script does not end");

	return result;
}

enum script_result run(const struct script *script)
{
	output[0] = '\0';
	zassert_ok(script_start(script));

	return wait_end();
}

enum script_result run_bytes(const void *data, size_t size)
{
	static struct script script = {.name = "test"};

	script.text = data;
	script.size = size;

	return run(&script);
}

/* An error of a script without line numbers shows the name of the script. */
ZTEST(script_bytecode, test_stripped)
{
	static const char fault[] __aligned(4) = {
#include <fault_stripped.luac.inc>
	};
	static const char raise[] __aligned(4) = {
#include <raise_stripped.luac.inc>
	};

	zassert_equal(run_bytes(fault, sizeof(fault)), SCRIPT_FAILED);
	zassert_not_null(strstr(message, "test: attempt to index a nil value"), "%s", message);
	zassert_is_null(strstr(message, "?:?"), "%s", message);

	zassert_equal(run_bytes(raise, sizeof(raise)), SCRIPT_FAILED);
	zassert_str_equal(message, "test: the sensor failed");
}

/* Without line numbers, the warning of a timer shows the name of the script. */
ZTEST(script_bytecode, test_stripped_timer)
{
	static const char timer[] __aligned(4) = {
#include <timer_stripped.luac.inc>
	};

	zassert_equal(run_bytes(timer, sizeof(timer)), SCRIPT_DONE, "%s", message);
	zassert_not_null(strstr(output, "test: warning: timer of 0 s expired "), "%s", output);
}

/* A compiled script has parameters, with and without names and line numbers. */
ZTEST(script_bytecode, test_params)
{
	static const char names[] __aligned(4) = {
#include <params.luac.inc>
	};
	static const char stripped[] __aligned(4) = {
#include <params_stripped.luac.inc>
	};
	const struct {
		const char *data;
		size_t size;
	} scripts[] = {{names, sizeof(names)}, {stripped, sizeof(stripped)}};
	const struct script_param values[] = {
		script_param_untyped("volume", "3"),
		script_param_untyped("volume", "7"),
	};

	for (size_t i = 0; i < ARRAY_SIZE(scripts); i++) {
		const struct script script = {
			.name = "test",
			.text = scripts[i].data,
			.size = scripts[i].size,
		};

		output[0] = '\0';
		zassert_ok(script_start_params(&script, &values[0], 1, NULL));
		zassert_equal(wait_end(), SCRIPT_DONE, "%s", message);
		zassert_str_equal(output, "3\ttest\n", "%s", output);
		zassert_ok(script_start_params(&script, &values[1], 1, NULL));
		zassert_equal(wait_end(), SCRIPT_REFUSED);
		zassert_str_equal(message, "test: parameter volume: more than the maximum 5", "%s",
				  message);
	}
}

/* Run a script that waits in line 2, and return the line of the status. */
static int line_of_status(const void *data, size_t size)
{
	static struct script script = {.name = "wait"};
	struct script_strand strand;
	struct script_status status;

	script.text = data;
	script.size = size;
	output[0] = '\0';
	zassert_ok(script_start(&script));
	k_msleep(100);
	zassert_ok(script_status_get(&status, &strand, 1));
	zassert_equal(status.strand_count, 1);
	zassert_equal(wait_end(), SCRIPT_DONE, "%s", message);

	return strand.line;
}

/* Without line numbers, the status has no line and the trace shows nothing. */
ZTEST(script_bytecode, test_status_and_trace)
{
	static const char lines[] __aligned(4) = {
#include <wait.luac.inc>
	};
	static const char stripped[] __aligned(4) = {
#include <wait_stripped.luac.inc>
	};

	script_trace_set(true);
	zassert_equal(line_of_status(lines, sizeof(lines)), 2);
	zassert_not_null(strstr(output, "trace: line 2\n"), "%s", output);
	zassert_equal(line_of_status(stripped, sizeof(stripped)), -1);
	zassert_str_equal(output, "");
	script_trace_set(false);
}

#ifdef CONFIG_LUA_PARSER
static const char compiled[] __aligned(4) = {
#include <work.luac.inc>
};

/* With the option, a firmware with the parser takes text and compiled scripts. */
ZTEST(script_bytecode, test_text_and_compiled)
{
	static const char text[] = "print('text')";

	zassert_equal(run_bytes(text, strlen(text)), SCRIPT_DONE, "%s", message);
	zassert_str_equal(output, "text\n");
	zassert_equal(run_bytes(compiled, sizeof(compiled)), SCRIPT_DONE, "%s", message);
	zassert_str_equal(output, "sum\t5050\t192\n");
}
#endif

/* A failed test must not disturb the next one. */
static void after(void *fixture)
{
	ARG_UNUSED(fixture);

	script_trace_set(false);
	if (script_abort() == 0) {
		k_sem_take(&end, K_SECONDS(5));
	}
	k_sem_reset(&end);
}

ZTEST_SUITE(script_bytecode, NULL, NULL, NULL, after, NULL);
