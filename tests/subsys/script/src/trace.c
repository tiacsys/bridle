/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The trace of the lines */

#include <string.h>

#include "common.h"

ZTEST(script, test_trace)
{
	static const char text[] = "local function f(x)\n"
				   "    return x\n"
				   "end\n"
				   "for i = 1, 2 do\n"
				   "    f(i)\n"
				   "end\n"
				   "function teardown()\n"
				   "    print('end')\n"
				   "end";

	expect(text, SCRIPT_DONE, "end\n", "");
	zassert_equal(trace_count, 0);

	/* The setting stays for the next script. */
	script_trace_set(true);
	for (int i = 0; i < 2; i++) {
		expect(text, SCRIPT_DONE, "end\n", "");
		zassert_str_equal(trace_lines, "3 4 5 2 4 5 2 4 9 7 9 8 9 ", "<%s>", trace_lines);
	}

	script_trace_set(false);
	expect(text, SCRIPT_DONE, "end\n", "");
	zassert_equal(trace_count, 0);
}

/* Switch the trace while a script calculates or waits. */
ZTEST(script, test_trace_switch)
{
	static const char *const texts[] = {
		"while true do\nend",
		"while true do\nsleep(0.01)\nend",
		"wait_until(function()\nreturn false\nend)",
		"parallel(function()\nwhile true do\nsleep(0.01)\nend end)",
	};

	ARRAY_FOR_EACH(texts, i) {
		int count;

		start(texts[i]);
		k_msleep(50);
		zassert_equal(trace_count, 0, "%s", texts[i]);
		script_trace_set(true);
		k_msleep(250);
		zassert_true(trace_count > 1, "%s: %d", texts[i], trace_count);

		script_trace_set(false);
		k_msleep(20);
		count = trace_count;
		k_msleep(250);
		zassert_equal(trace_count, count, "%s", texts[i]);
		zassert_ok(script_abort());
		wait_for_end();
	}
}

/* The trace takes more time than teardown() has. teardown() must still end its work. */
ZTEST(script, test_trace_in_teardown)
{
	script_trace_set(true);
	trace_delay = 10;
	expect("function teardown()\n"
	       "print('begin')\n"
	       "local n = 0\n"
	       "for i = 1, 100 do\n"
	       "n = n + 1\n"
	       "end\n"
	       "print(n)\n"
	       "end",
	       SCRIPT_DONE, "begin\ntrace: off, because teardown() reached its time limit\n100\n",
	       "");
	zassert_true(trace_count < 100, "%d", trace_count);

	expect("function teardown() print('begin') while true do\nend end", SCRIPT_ABORTED,
	       "begin\ntrace: off, because teardown() reached its time limit\n",
	       "teardown() took more than");
}

/* A line can come at the end of a long chain of calls and with a full heap. */
ZTEST(script, test_trace_limits)
{
	script_trace_set(true);
	expect("local function f()\n"
	       "return pcall(f)\n"
	       "end\n"
	       "f() print('end')",
	       SCRIPT_DONE, "end\n", "");
	expect("local function f()\n"
	       "local s = ('x'):gsub('x', f)\n"
	       "end\n"
	       "pcall(f) print('end')",
	       SCRIPT_DONE, "end\n", "");
	expect("local t = {}\n"
	       "pcall(function()\n"
	       "while true do\n"
	       "t = {t}\n"
	       "end; end)\n"
	       "t = nil print('end')",
	       SCRIPT_DONE, "end\n", "");
	zassert_true(trace_count > 10);
}
