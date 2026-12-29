/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* A listener for print() */

#include <string.h>

#include "common.h"

char prints[128];
static int64_t print_ticks;
/* The call for the output of the same line came first. */
static bool after_output;

static void clear(const struct script *script)
{
	ARG_UNUSED(script);

	prints[0] = '\0';
	after_output = false;
}

static void save_print(const struct script *script, const char *line)
{
	size_t used = strlen(prints);

	ARG_UNUSED(script);

	print_ticks = k_uptime_ticks();
	snprintk(&prints[used], sizeof(prints) - used, "%s\n", line);
	/* Then the output has fewer lines. */
	after_output = after_output || strlen(output) >= strlen(prints);
}

/* The linker sorts the listeners by name: this one comes after test_listener. */
SCRIPT_LISTENER_PRINT_DEFINE(z_print_listener, clear, save_print, NULL);

ZTEST(script, test_print_listener)
{
	expect("print('a', 1) sleep(0.02) print('b')", SCRIPT_DONE, "a\t1\nb\n", "");
	zassert_str_equal(prints, "a\t1\nb\n");
	zassert_false(after_output);
	zassert_true(report.end_ticks >= print_ticks);
	zassert_true(k_ticks_to_ms_floor64(report.end_ticks) <= report_time);

	/* The second error is a line of the output, but the script did not print it. */
	expect("function teardown() print('c') error('two') end error('one')", SCRIPT_FAILED,
	       "c\ntest:1: two\n", "test:1: one");
	zassert_str_equal(prints, "c\n");
}

#ifdef CONFIG_SCRIPT_TRACE
ZTEST(script, test_print_listener_without_trace)
{
	script_trace_set(true);
	expect("local x = 1\nprint(x)", SCRIPT_DONE, "1\n", "");
	zassert_true(trace_count > 0);
	zassert_str_equal(prints, "1\n");
}
#endif
