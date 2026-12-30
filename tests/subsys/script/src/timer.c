/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The table "timer" */

#include <stdlib.h>
#include <string.h>

#include "common.h"

#ifdef CONFIG_SCRIPT_LUA_TIMER

/* The number of times that a text is in the output */
static int count(const char *text)
{
	int n = 0;

	for (const char *p = strstr(output, text); p != NULL; p = strstr(p + 1, text)) {
		n++;
	}

	return n;
}

/* Run a text to its successful end. */
static void run(const char *text)
{
	start(text);
	wait_for_end();
	zassert_equal(report.result, SCRIPT_DONE, "%s: %s", text, message);
}

/* Takes 200 ms of simulated time, but the script does not wait. */
static int calculate(void)
{
	k_busy_wait(200000);

	return 0;
}

ZTEST(script, test_timer_counts_from_start)
{
	request = calculate;
	expect("local begin = event.now()\n"
	       "local t = timer.start(0.5)\n"
	       "print('now')\n"
	       "t:join()\n"
	       "local time = event.now() - begin\n"
	       "print(time >= 500 and time < 600)",
	       SCRIPT_DONE, "now\ntrue\n", "");
}

ZTEST(script, test_timer_in_time)
{
	expect("local t = timer.start(0.2)\n"
	       "print(t:finished())\n"
	       "local late = t:join()\n"
	       "print(late, t:finished())\n"
	       "sleep(0.1)\n"
	       "print(t:join())",
	       SCRIPT_DONE, "false\n0.0\ttrue\n0.0\n", "");
}

ZTEST(script, test_timer_late)
{
	run("local t = timer.start(0.1)\n"
	    "sleep(0.45)\n"
	    "local late = t:join()\n"
	    "print(late >= 0.34 and late < 0.4)");

	/* The warning goes the same way as print(). */
	zassert_equal(count("test:3: warning: timer of 0.1 s expired 0.3"), 1, "%s", output);
	zassert_equal(count(" s before join()\ntrue\n"), 1, "%s", output);
	zassert_not_null(strstr(prints, "test:3: warning: timer"), "%s", prints);
}

ZTEST(script, test_timer_second_join)
{
	/* finished() does not warn, and only the first join() does. */
	run("local t = timer.start(0.01)\n"
	    "sleep(0.1)\n"
	    "print(t:finished(), t:finished())\n"
	    "local a = t:join()\n"
	    "sleep(0.1)\n"
	    "local b = t:join()\n"
	    "print(a > 0, a == b)");
	zassert_equal(count("true\ttrue\ntest:4: warning: "), 1, "%s", output);
	zassert_equal(count("warning"), 1, "%s", output);
	zassert_equal(count("\ntrue\ttrue\n"), 1, "%s", output);
}

ZTEST(script, test_timer_cancel)
{
	expect("local t = timer.start(0.01)\n"
	       "sleep(0.1)\n"
	       "t:cancel()\n"
	       "print(t:finished(), t:join())\n"
	       "local long = timer.start(1000)\n"
	       "print(long:finished())\n"
	       "long:cancel()\n"
	       "long:cancel()\n"
	       "print(long:finished(), long:join())",
	       SCRIPT_DONE, "true\t0.0\nfalse\ntrue\t0.0\n", "");

	/* cancel() ends a join() that already waits. */
	expect("local t = timer.start(1000)\n"
	       "spawn(function() sleep(0.05) t:cancel() end)\n"
	       "print(t:join())",
	       SCRIPT_DONE, "0.0\n", "");
}

ZTEST(script, test_timer_join_with_other_functions)
{
	expect("local t = timer.start(0.2)\n"
	       "spawn(function() sleep(0.05) print('other') end)\n"
	       "print(t:join())",
	       SCRIPT_DONE, "other\n0.0\n", "");
	expect("local t = timer.start(0.1)\n"
	       "parallel(function() print(t:join()) end, function() print(t:join()) end)",
	       SCRIPT_DONE, "0.0\n0.0\n", "");

	run("local t = timer.start(0)\n"
	    "sleep(0.05)\n"
	    "parallel(function() t:join() end, function() t:join() end)");
	zassert_equal(count("warning"), 1, "%s", output);

	/* A join() lets all others run, also if there is nothing to wait for. */
	run("local t = timer.start(0)\n"
	    "sleep(0.05)\n"
	    "spawn(function() while true do t:join() end; end)\n"
	    "for i = 1, 3 do sleep(0.01) print(i) end");
	zassert_equal(count("warning"), 1, "%s", output);
	zassert_equal(count("1\n2\n3\n"), 1, "%s", output);
}

/* A join() that cannot print its warning does not count. */
ZTEST(script, test_timer_full_heap)
{
	/* Without the garbage collection, the script cannot free memory. */
	if (IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF)) {
		ztest_test_skip();
	}

	run("local t = timer.start(0)\n"
	    "sleep(0.05)\n"
	    "local keep\n"
	    "local function fill() while true do keep = {keep} end; end\n"
	    "pcall(fill)\n"
	    "local ok, error = pcall(t.join, t)\n"
	    "keep = nil\n"
	    "print(ok, error)\n"
	    "print(t:join() > 0)");
	zassert_equal(count("false\tnot enough memory\ntest:9: warning: "), 1, "%s", output);
	zassert_equal(count("warning"), 1, "%s", output);
	zassert_equal(count("\ntrue\n"), 1, "%s", output);
}

/* The warning shows the number, not the argument as it is. */
ZTEST(script, test_timer_time_in_warning)
{
	run("local t = timer.start(' 0\\n')\n"
	    "local u = timer.start(0.01)\n"
	    "sleep(0.05)\n"
	    "t:join()\n"
	    "u:join()");
	zassert_equal(count("test:4: warning: timer of 0 s expired "), 1, "%s", output);
	zassert_equal(count("test:5: warning: timer of 0.01 s expired "), 1, "%s", output);
}

/* The warning names the line of the script, also if another function calls join(). */
ZTEST(script, test_timer_line_of_warning)
{
	run("local t = timer.start(0)\n"
	    "sleep(0.05)\n"
	    "local function f()\n"
	    "  t:join()\n"
	    "end\n"
	    "f()");
	zassert_equal(count("test:4: warning: timer of 0 s expired "), 1, "%s", output);

	run("local t = timer.start(0)\n"
	    "sleep(0.05)\n"
	    "print(pcall(t.join, t))");
	zassert_equal(count("test:3: warning: "), 1, "%s", output);
	zassert_equal(count("\ntrue\t0.0"), 1, "%s", output);
}

ZTEST(script, test_timer_cannot_wait)
{
	expect("local t = timer.start(1) wait_until(function() t:join() end)", SCRIPT_FAILED, "",
	       "test:1: a condition cannot call join()");
	expect("local t = timer.start(1) table.sort({2, 1}, function() t:join() end)",
	       SCRIPT_FAILED, "", "test:1: join() cannot wait inside a library function");
}

ZTEST(script, test_timer_arguments)
{
	static const struct {
		const char *text;
		const char *error;
	} cases[] = {
		{"timer.start()", "test:1: bad argument #1 to 'start' (number expected"},
		{"timer.start('x')", "test:1: bad argument #1 to 'start' (number expected"},
		{"timer.start(-1)",
		 "test:1: bad argument #1 to 'start' (the time must not be negative)"},
		{"timer.start(0/0)",
		 "test:1: bad argument #1 to 'start' (the time must not be negative)"},
		{"timer.start(1).join()", "test:1: bad argument #1 to 'join' (timer expected"},
		{"timer.start(1).finished(1)",
		 "test:1: bad argument #1 to 'finished' (timer expected"},
		{"local h = spawn(print) timer.start(1).cancel(h)",
		 "test:1: bad argument #1 to 'cancel' (timer expected"},
	};

	ARRAY_FOR_EACH(cases, i) {
		expect(cases[i].text, SCRIPT_FAILED, "", cases[i].error);
	}

	expect("print(getmetatable(timer.start(1)))", SCRIPT_DONE, "false\n", "");
}

ZTEST(script, test_timer_zero_and_long)
{
	expect("local t = timer.start(0) print(t:join())", SCRIPT_DONE, "0.0\n", "");
	expect("local a, b = timer.start(math.huge), timer.start(1e30)\n"
	       "sleep(0.05)\n"
	       "print(a:finished(), b:finished())",
	       SCRIPT_DONE, "false\tfalse\n", "");
}

/* A handle needs no kernel object: the script can drop it at any time. */
ZTEST(script, test_timer_handle)
{
	expect("for i = 1, 100 do timer.start(i) end\n"
	       "spawn(function() sleep(0.01) pcall(collectgarbage) end)\n"
	       "print(timer.start(0.05):join())",
	       SCRIPT_DONE, "0.0\n", "");

	/* A handle of the outer lines also works in teardown(). */
	expect("local t\n"
	       "function main() t = timer.start(0.05) end\n"
	       "function teardown() print(t:join()) end",
	       SCRIPT_DONE, "0.0\n", "");
}

static void check_end(int (*request_end)(void), enum script_result result)
{
	start("local t = timer.start(100)\n"
	      "function main()\n"
	      "  spawn(function() while true do sleep(0.01) end; end)\n"
	      "  print('wait')\n"
	      "  t:join()\n"
	      "  print('not here')\n"
	      "end\n"
	      "function teardown() print('teardown') end");
	zassert_true(WAIT_FOR(output[0] != '\0', 5000000, k_msleep(1)));
	k_msleep(50);

#ifdef CONFIG_SCRIPT_STATUS
	struct script_status status;
	struct script_strand strands[2];

	zassert_ok(script_status_get(&status, strands, ARRAY_SIZE(strands)));
	zassert_equal(strands[0].line, 5);
	zassert_str_equal(strands[0].wait, "join");
#endif

	zassert_ok(request_end());
	wait_for_end();
	zassert_equal(report.result, result, "%s", message);
}

ZTEST(script, test_timer_stop_and_abort)
{
	check_end(script_stop, SCRIPT_STOPPED);
	zassert_str_equal(output, "wait\nteardown\n");

	check_end(script_abort, SCRIPT_ABORTED);
	zassert_str_equal(output, "wait\n");
}

#else /* CONFIG_SCRIPT_LUA_TIMER */

ZTEST(script, test_no_timer)
{
	expect("print(timer)", SCRIPT_DONE, "nil\n", "");
}

#endif /* CONFIG_SCRIPT_LUA_TIMER */
