/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The modes of the garbage collection */

#include <string.h>

#include "common.h"

/* Much more garbage than the heap can hold */
#define GARBAGE "for i = 1, 20000 do local t = {i} end "

/* Run a text that prints "ready" at its end and then waits. */
static struct script_status run_until_ready(const char *text)
{
	struct script_status status;
	struct script_strand strand;

	start(text);
	zassert_true(WAIT_FOR(strstr(output, "ready\n") != NULL || script_running() == NULL,
			      60000000, k_msleep(1)));
	zassert_ok(script_status_get(&status, &strand, 1), "%s", message);
	TC_PRINT("%u collections, longest pause %u us\n", status.collections,
		 status.longest_pause_us);
	zassert_ok(script_abort());
	wait_for_end();

	return status;
}

/* The status starts again with each script. */
ZTEST(script, test_collect_status)
{
	struct script_status status = run_until_ready(
		IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF) ? "print('ready') sleep(1000)"
						     : GARBAGE "print('ready') sleep(1000)");

	if (!IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF)) {
		zassert_true(status.collections > 5, "%u", status.collections);
		/* The time of native_sim does not continue during a collection. */
		zassert_true(IS_ENABLED(CONFIG_ARCH_POSIX) || status.longest_pause_us > 0);
		status = run_until_ready("print('ready') event.block(100)");
	}
	/* Also a short script has some garbage. */
	zassert_true(status.collections <= 5, "%u", status.collections);
	if (!IS_ENABLED(CONFIG_SCRIPT_LUA_GC_AUTOMATIC)) {
		zassert_equal(status.collections, 0, "%u", status.collections);
		zassert_equal(status.longest_pause_us, 0, "%u", status.longest_pause_us);
	}
}

/*
 * The library for texts calls the collector itself. After an update of Lua, a new call of
 * this kind can appear, and this test finds it.
 */
ZTEST(script, test_collect_long_texts)
{
	struct script_status status;

	if (IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF)) {
		status = run_until_ready(
			"function main() for i = 1, 2000 do ('x'):rep(300) end; end\n"
			"function teardown() print('ready') sleep(1000) end");
		zassert_equal(status.phase, SCRIPT_PHASE_TEARDOWN);
		zassert_equal(status.collections, 0, "%u", status.collections);
	} else {
		status = run_until_ready("for i = 1, 500 do ('x'):rep(300)\n"
					 "string.format('%s', ('x'):rep(200 + i))\n"
					 "table.concat({('x'):rep(400), 'y'}) sleep(0.05) end\n"
					 "print('ready') sleep(1000)");
		zassert_true(status.collections > 5, "%u", status.collections);
	}
	if (!IS_ENABLED(CONFIG_SCRIPT_LUA_GC_AUTOMATIC)) {
		zassert_equal(status.longest_pause_us, 0, "%u us", status.longest_pause_us);
	}
}

#ifdef CONFIG_SCRIPT_LUA_GC_WAITING
/* If there is enough time to wait, the script never pauses. */
ZTEST(script, test_collect_while_waiting)
{
	struct script_status status;

	status = run_until_ready("function main() for i = 1, 500 do\n"
				 "  for j = 1, 50 do local t = {j} end\n"
				 "  sleep(0.05)\n"
				 "end print('ready') sleep(1000) end");
	zassert_true(status.collections > 50, "%u", status.collections);
	zassert_equal(status.longest_pause_us, 0, "%u us", status.longest_pause_us);
}

/* After a slow step, the engine still collects in the next waits. */
ZTEST(script, test_collect_after_slow_step)
{
	struct script_status status;

	status = run_until_ready("local w, key = setmetatable({}, {__mode = 'k'}), {}\n"
				 "local first = key\n"
				 "for i = 1, 150 do local n = {} w[key] = n key = n end\n"
				 "sleep(1) w, key, first = nil\n"
				 "for i = 1, 300 do\n"
				 "  for j = 1, 20 do local t = {j} end\n"
				 "  sleep(0.005)\n"
				 "end print('ready') sleep(1000)");
	zassert_true(status.collections > 20, "%u", status.collections);
	zassert_equal(status.longest_pause_us, 0, "%u us", status.longest_pause_us);
}

/* A script cannot change the mode, but it can collect at a good time. */
ZTEST(script, test_collect_control)
{
	static const char *const calls[] = {"'stop'", "'restart'", "'generational'", "'param'"};
	char text[64];

	ARRAY_FOR_EACH(calls, i) {
		snprintk(text, sizeof(text), "collectgarbage(%s)", calls[i]);
		expect(text, SCRIPT_FAILED, "", "test:1: the engine controls the garbage");
	}
	expect("collectgarbage() print(collectgarbage('isrunning'))", SCRIPT_DONE, "false\n", "");
}
#endif

#ifdef CONFIG_SCRIPT_LUA_GC_OFF
/* Without a collection, a full heap ends the script. */
ZTEST(script, test_collect_off)
{
	struct script_status status;

	status = run_until_ready("function main() " GARBAGE "end\n"
				 "function teardown() print('ready') sleep(1000) end");
	zassert_equal(status.phase, SCRIPT_PHASE_TEARDOWN);
	zassert_equal(status.collections, 0);
	zassert_equal(status.longest_pause_us, 0);

	/* teardown() has memory of its own, and the next script gets an empty heap. */
	for (int i = 0; i < 3; i++) {
		expect("function main() " GARBAGE "end\n"
		       "function teardown() for i = 1, 20 do print('x' .. i) end; end",
		       SCRIPT_FAILED,
		       "x1\nx2\nx3\nx4\nx5\nx6\nx7\nx8\nx9\nx10\nx11\nx12\nx13\nx14\nx15\nx16\n"
		       "x17\nx18\nx19\nx20\n",
		       "test:1: not enough memory");
	}

	expect("collectgarbage()", SCRIPT_FAILED, "", "test:1: the garbage collection is off");
	expect("collectgarbage('step')", SCRIPT_FAILED, "",
	       "test:1: the garbage collection is off");
	expect("print(collectgarbage('count') > 1)", SCRIPT_DONE, "true\n", "");
}
#endif
