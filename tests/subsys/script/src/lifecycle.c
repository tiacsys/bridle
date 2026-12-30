/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Start, order of the functions, end, and report */

#include <string.h>

#include "common.h"

#define TEARDOWN "function teardown() print('teardown') end\n"
#define SETUP    "function setup() print('setup') end\n"
#define MAIN     "function main() print('main') end\n"
#define HANG     "while true do end\n"

ZTEST(script, test_plain_lines)
{
	expect("print('a', 1, nil) print()", SCRIPT_DONE, "a\t1\tnil\n\n", "");
	expect(TEARDOWN "print('a')", SCRIPT_DONE, "a\nteardown\n", "");
	expect("", SCRIPT_DONE, "", "");
	expect("#!/usr/bin/lua\nprint(1) x = = 1", SCRIPT_FAILED, "", "test:2: unexpected symbol");
	expect("#!/usr/bin/lua", SCRIPT_DONE, "", "");
}

ZTEST(script, test_order)
{
	expect(TEARDOWN MAIN SETUP, SCRIPT_DONE, "setup\nmain\nteardown\n", "");
	expect(MAIN, SCRIPT_DONE, "main\n", "");
	expect(MAIN TEARDOWN, SCRIPT_DONE, "main\nteardown\n", "");
	expect("print('top')" SETUP, SCRIPT_FAILED, "top\n",
	       "test: setup() needs a function main()");
}

ZTEST(script, test_errors)
{
	expect("x = = 1", SCRIPT_FAILED, "", "test:1: unexpected symbol");
	expect(TEARDOWN "\nerror('bad')", SCRIPT_FAILED, "teardown\n", "test:3: bad");
	expect(TEARDOWN MAIN "function setup() error('bad') end", SCRIPT_FAILED, "teardown\n",
	       "test:3: bad");
	expect(TEARDOWN "function main() local x = nil + 1 end", SCRIPT_FAILED, "teardown\n",
	       "test:2: attempt to perform arithmetic on a nil value");
	expect("error('bad', 0)", SCRIPT_FAILED, "", "test:1: bad");
	expect("error({})", SCRIPT_FAILED, "", "test: the error is a table");
	expect("print(pcall(error, 'bad'))", SCRIPT_DONE, "false\tbad\n", "");
}

ZTEST(script, test_teardown_error)
{
	expect("function teardown() error('second') end", SCRIPT_FAILED, "", "test:1: second");
	expect("function teardown() error('second') end error('first')", SCRIPT_FAILED,
	       "test:1: second\n", "test:1: first");
}

ZTEST(script, test_stop)
{
	start(SETUP TEARDOWN "function main() " HANG "end");
	k_msleep(50);
	zassert_not_null(script_running());
	zassert_ok(script_stop());
	wait_for_end();
	zassert_equal(report.result, SCRIPT_STOPPED);
	zassert_str_equal(output, "setup\nteardown\n");
	zassert_true(report.duration_ms >= 50);

	zassert_equal(script_stop(), -ESRCH);
	zassert_equal(script_abort(), -ESRCH);
}

ZTEST(script, test_stop_during_setup)
{
	start(MAIN TEARDOWN "function setup() " HANG "end");
	k_msleep(50);
	zassert_ok(script_stop());
	wait_for_end();
	zassert_equal(report.result, SCRIPT_STOPPED);
	zassert_str_equal(output, "teardown\n");
}

/* A request with the number of another run has no effect. */
ZTEST(script, test_end_one_run)
{
	static const char text[] = "function main() sleep(60) end";
	const struct script script = {.name = "test", .text = text, .size = sizeof(text) - 1};
	uint32_t number;

	zassert_ok(script_start_params(&script, NULL, 0, &number));
	zassert_equal(script_stop_run(number - 1), -ESRCH);
	zassert_equal(script_abort_run(number + 1), -ESRCH);
	k_msleep(10);
	zassert_not_null(script_running());

	zassert_ok(script_stop_run(number));
	wait_for_end();
	zassert_equal(report.result, SCRIPT_STOPPED);
	zassert_equal(script_stop_run(number), -ESRCH);

	zassert_ok(script_start_params(&script, NULL, 0, &number));
	zassert_ok(script_abort_run(number));
	wait_for_end();
	zassert_equal(report.result, SCRIPT_ABORTED);
}

ZTEST(script, test_abort)
{
	start(SETUP TEARDOWN "function main() " HANG "end");
	k_msleep(50);
	zassert_ok(script_abort());
	wait_for_end();
	zassert_equal(report.result, SCRIPT_ABORTED);
	zassert_str_equal(output, "setup\n");
}

ZTEST(script, test_hanging_teardown)
{
	int64_t begin = k_uptime_get();

	expect("function teardown() " HANG "end", SCRIPT_ABORTED, "", "teardown() took more");
	zassert_true(k_uptime_get() - begin >= CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS);

	/* stop has no effect on teardown(), abort has */
	start("function teardown() " HANG "end");
	k_msleep(50);
	zassert_ok(script_stop());
	k_msleep(50);
	zassert_not_null(script_running());
	zassert_ok(script_abort());
	wait_for_end();
	zassert_equal(report.result, SCRIPT_ABORTED);
	zassert_true(report.duration_ms < CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS);
}

ZTEST(script, test_start)
{
	static const struct script other = {.name = "other", .text = "", .size = 0};
	static const struct script empty;

	start(HANG);
	zassert_equal(script_start(&other), -EBUSY);
	zassert_ok(script_abort());
	wait_for_end();

	zassert_equal(script_start(NULL), -EINVAL);
	zassert_equal(script_start(&empty), -EINVAL);
}

ZTEST(script, test_registered_script)
{
	const struct script *heat = script_find("heat");

	zassert_is_null(script_find("hea"));
	zassert_not_null(heat);
	output[0] = '\0';
	zassert_ok(script_start(heat));
	wait_for_end();
	zassert_equal(report.result, SCRIPT_DONE, "%s", message);
	zassert_equal_ptr(report.script, heat);
	zassert_str_equal(output, "power\t100\n");
}

/* These names give the same C identifier. */
ZTEST(script, test_similar_names)
{
	zassert_not_null(script_find("same-name"));
	zassert_not_null(script_find("same_name"));
}

static int runs_left;

static void start_again(const struct script_report *r)
{
	if (runs_left > 0) {
		runs_left--;
		zassert_ok(script_start(r->script));
	}
}

SCRIPT_LISTENER_DEFINE(a_listener, NULL, start_again);

ZTEST(script, test_start_from_listener)
{
	runs_left = 2;
	start("print('run')");
	k_msleep(200);
	zassert_str_equal(output, "run\nrun\nrun\n");
	zassert_is_null(script_running());
}

ZTEST(script, test_byte_order_mark)
{
	expect("\xef\xbb\xbfprint('a')\nerror('b')", SCRIPT_FAILED, "a\n", "test:2: b");
	expect("\xef\xbb\xbf#!/usr/bin/lua\nerror('b')", SCRIPT_FAILED, "", "test:2: b");
	expect("\xef\xbb\xbf", SCRIPT_DONE, "", "");
	expect("\xef\xbb", SCRIPT_FAILED, "", "test:1: ");
	/* Bytecode is not a script, also after the mark. */
	expect("\xef\xbb\xbf\x1bLua", SCRIPT_FAILED, "", "test: ");
}
