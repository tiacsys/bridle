/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* sleep() and wait_until() */

#include <stdlib.h>
#include <string.h>

#include "common.h"

#define NOW "local begin = event.now()\n"

ZTEST(script, test_sleep)
{
	expect("sleep(0.1) print('end')", SCRIPT_DONE, "end\n", "");
	zassert_between_inclusive(report.duration_ms, 100, 200);
	expect("for i = 1, 5 do sleep(0) end", SCRIPT_DONE, "", "");
	expect("sleep(-1)", SCRIPT_FAILED, "", "test:1: bad argument #1 to 'sleep'");
	expect("sleep(0/0)", SCRIPT_FAILED, "", "test:1: bad argument #1 to 'sleep'");
	expect("sleep()", SCRIPT_FAILED, "", "test:1: bad argument #1 to 'sleep'");
}

ZTEST(script, test_sleep_in_each_function)
{
	expect("sleep(0.01) print('top')\n"
	       "function setup() sleep(0.01) print('setup') end\n"
	       "function main() sleep(0.01) print('main') end\n"
	       "function teardown() sleep(0.01) print('teardown') end",
	       SCRIPT_DONE, "top\nsetup\nmain\nteardown\n", "");
}

ZTEST(script, test_condition)
{
	expect("wait_until(function() return true end) print('end')", SCRIPT_DONE, "end\n", "");

	/* A change in an interrupt wakes the script before the next regular check. */
	expect(NOW "event.after(30, true) wait_until(event.happened)\n"
		   "local time = event.now() - begin assert(time >= 30 and time < 70, time)",
	       SCRIPT_DONE, "", "");

	/* The regular check finds changes that nobody reports. */
	expect(NOW "event.after(30, false) wait_until(event.happened)\n"
		   "local time = event.now() - begin assert(time > 70 and time < 150, time)",
	       SCRIPT_DONE, "", "");
}

/* A change between the command and the wait is not lost. */
ZTEST(script, test_change_before_wait)
{
	expect(NOW "event.after(1, true) while event.now() < begin + 20 do end\n"
		   "wait_until(event.happened, {timeout = 0})",
	       SCRIPT_DONE, "", "");
}

ZTEST(script, test_condition_waits_without_cpu)
{
	int checks;

	expect("n = 0 pcall(wait_until, function() n = n + 1 end, {timeout = 1})\n"
	       "print(n)",
	       SCRIPT_DONE, output, "");
	checks = strtol(output, NULL, 10);
	zassert_between_inclusive(checks, 8, 13, "%d checks", checks);
}

ZTEST(script, test_true_at_one_moment)
{
	/* Each part becomes true, but never both together. */
	expect(NOW "local function early() return event.now() < begin + 100 end\n"
		   "local function late() return event.now() >= begin + 200 end\n"
		   "wait_until(function() return early() and late() end, {timeout = 0.4})",
	       SCRIPT_FAILED, "", "test:4: timeout after 0.4 s");
}

/* If a service reports a change while the condition runs, the engine checks it again. */
ZTEST(script, test_change_during_check)
{
	expect("local n = 0\n"
	       "wait_until(function() n = n + 1 if n == 1 then event.change() end\n"
	       "return n == 1 or n == 4 end) print(n)",
	       SCRIPT_DONE, "4\n", "");

	/* Changes without an end do not prevent the end of the wait. */
	expect("local n = 0\n"
	       "wait_until(function() n = n + 1 event.change() return true end) print(n)",
	       SCRIPT_DONE, "10\n", "");
}

ZTEST(script, test_timeout)
{
	expect("\nwait_until(function() end, {timeout = 0.2})", SCRIPT_FAILED, "",
	       "test:2: timeout after 0.2 s");
	zassert_between_inclusive(report.duration_ms, 200, 300);
	expect("print(pcall(wait_until, function() end, {timeout = 0}))", SCRIPT_DONE,
	       "false\ttimeout after 0 s\n", "");

	/* The condition can become true at the last moment. */
	expect(NOW "wait_until(function() return event.now() >= begin + 50 end, {timeout = 0.05})",
	       SCRIPT_DONE, "", "");

	/* Without the option, there is no limit. */
	expect(NOW "wait_until(function() return event.now() >= begin + 300 end, {})", SCRIPT_DONE,
	       "", "");
}

ZTEST(script, test_wait_until_arguments)
{
	expect("wait_until(event.happened())", SCRIPT_FAILED, "",
	       "test:1: bad argument #1 to 'wait_until' (function expected");
	expect("wait_until(print, 5)", SCRIPT_FAILED, "",
	       "test:1: bad argument #2 to 'wait_until' (table expected");
	expect("wait_until(print, {timeout = 'x'})", SCRIPT_FAILED, "",
	       "test:1: bad argument #2 to 'wait_until' (timeout must be");
	expect("wait_until(print, {timeout = -1})", SCRIPT_FAILED, "",
	       "test:1: bad argument #2 to 'wait_until' (timeout must be");
}

ZTEST(script, test_error_in_condition)
{
	expect("n = 0\n"
	       "print(pcall(wait_until, function() n = n + 1 if n > 2 then error('bad') end; end))",
	       SCRIPT_DONE, "false\ttest:2: bad\n", "");
}

ZTEST(script, test_condition_cannot_wait)
{
	static const struct {
		const char *call;
		const char *name;
	} calls[] = {
		{"sleep(0)", "sleep"},
		{"wait_until(print)", "wait_until"},
		{"pcall(sleep, 0) error('caught', 0)", NULL},
		{"parallel(print)", "parallel"},
		{"handle:join()", "join"},
	};
	char text[160];
	char error[64];

	ARRAY_FOR_EACH_PTR(calls, call) {
		snprintk(text, sizeof(text),
			 "handle = spawn(function() sleep(1) end)\n"
			 "wait_until(function() %s end)",
			 call->call);
		if (call->name != NULL) {
			snprintk(error, sizeof(error), "test:2: a condition cannot call %s()",
				 call->name);
		} else {
			strcpy(error, "test:2: caught");
		}
		expect(text, SCRIPT_FAILED, "", error);
	}
	expect("wait_until(sleep)", SCRIPT_FAILED, "", "test:1: a condition cannot call sleep()");
}

ZTEST(script, test_wait_in_library_function)
{
	expect("table.sort({1, 2}, function() sleep(0) end)", SCRIPT_FAILED, "",
	       "test:1: sleep() cannot wait inside a library function");
}

/* The script waits, and a request from outside ends it at once. */
static void end_waiting(const char *text, int (*end)(void), enum script_result result)
{
	int64_t begin;

	start(text);
	k_msleep(50);
	zassert_not_null(script_running(), "%s: %s", text, message);
	begin = k_uptime_get();
	zassert_ok(end());
	wait_for_end();
	zassert_equal(report.result, result, "%s", text);
	zassert_true(report_time - begin < 40, "%s: %d ms", text, (int)(report_time - begin));
}

ZTEST(script, test_end_while_waiting)
{
	static const char *const waits[] = {
		"sleep(1000)",
		"sleep(math.huge)",
		"wait_until(function() end)",
		"while true do pcall(sleep, 1000) end",
		"while true do pcall(wait_until, function() end, {timeout = 1000}) end",
		"parallel(function() sleep(1000) end, function() sleep(1000) end)",
		"spawn(function() sleep(1000) end):join()",
	};
	char text[160];

	ARRAY_FOR_EACH(waits, i) {
		snprintk(text, sizeof(text), "function teardown() print('teardown') end\n%s",
			 waits[i]);
		end_waiting(text, script_stop, SCRIPT_STOPPED);
		zassert_str_equal(output, "teardown\n", "%s", text);
		end_waiting(text, script_abort, SCRIPT_ABORTED);
		zassert_str_equal(output, "", "%s", text);

		/* The same wait in teardown() */
		snprintk(text, sizeof(text), "function teardown() %s end", waits[i]);
		end_waiting(text, script_abort, SCRIPT_ABORTED);
		expect(text, SCRIPT_ABORTED, "", "teardown() took more than");
		zassert_between_inclusive(report.duration_ms, CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS,
					  CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS + 100);
	}
}
