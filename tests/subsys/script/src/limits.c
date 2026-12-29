/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* A bad script cannot prevent its end and cannot harm the firmware. */

#include <string.h>

#include "common.h"

/*
 * The scripts of this test end faster. QEMU counts the instructions, so the time does
 * not depend on the PC.
 */
#define MAX_DURATION_MS 200

/* On native_sim, only the end counts and not the time. */
#define RUN_TIME K_MSEC(IS_ENABLED(CONFIG_ARCH_POSIX) ? 20 : 100)

/* Each script in src/endless prints "ready" and then tries to run forever. */
static void end_all(int (*end)(void), enum script_result result, const char *lines)
{
	int count = 0;

	STRUCT_SECTION_FOREACH(script, script) {
		int64_t begin;
		int duration;

		if (strncmp(script->name, "endless_", strlen("endless_")) != 0) {
			continue;
		}

		output[0] = '\0';
		zassert_ok(script_start(script));
		zassert_true(WAIT_FOR(output[0] != '\0', 5000000, k_msleep(1)), "%s", script->name);
		k_sleep(RUN_TIME);
		count++;
		/* Without a garbage collection, some scripts end with an error. */
		if (IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF) && script_running() == NULL) {
			wait_for_end();
			zassert_equal(report.result, SCRIPT_FAILED);
			continue;
		}
		begin = k_uptime_get();
		zassert_ok(end(), "%s: %s", script->name, message);
		wait_for_end();
		duration = (int)(report_time - begin);
		zassert_equal(report.result, result, "%s: %s", script->name, message);
		zassert_str_equal(output, lines, "%s", script->name);
		TC_PRINT("%s ended after %d ms\n", script->name, duration);
		zassert_true(duration < MAX_DURATION_MS, "%s: %d ms", script->name, duration);
	}
	zassert_equal(count, 42 + (IS_ENABLED(CONFIG_LUA_LIB_COROUTINE) ? 8 : 0) +
				     IS_ENABLED(CONFIG_LUA_LIB_UTF8));
}

ZTEST(script, test_abort_always_wins)
{
#ifdef CONFIG_SCRIPT_STATUS
	watch_status();
#endif
	end_all(script_abort, SCRIPT_ABORTED, "ready\n");
#ifdef CONFIG_SCRIPT_STATUS
	end_watch_status();
#endif
}

ZTEST(script, test_stop_always_wins)
{
	end_all(script_stop, SCRIPT_STOPPED, "ready\nteardown\n");
}

#ifdef CONFIG_SCRIPT_TRACE
/* Each script must also end in time if the console is slow. */
ZTEST(script, test_stop_with_trace)
{
	script_trace_set(true);
	trace_delay = 10;
	end_all(script_stop, SCRIPT_STOPPED, "ready\nteardown\n");
}
#endif

#ifdef CONFIG_LUA_LIB_COROUTINE
/* The stop interrupts a coroutine, and teardown() uses it again. */
ZTEST(script, test_teardown_with_dead_coroutine)
{
	static const char *const names[] = {
		"teardown_close",
		"teardown_resume",
		"teardown_self",
		"teardown_wrap",
	};

	ARRAY_FOR_EACH(names, i) {
		for (int with_abort = 0; with_abort < 2; with_abort++) {
			output[0] = '\0';
			zassert_ok(script_start(script_find(names[i])));
			zassert_true(WAIT_FOR(output[0] != '\0', 5000000, k_msleep(1)));
			k_msleep(100);
			zassert_ok(script_stop());
			if (with_abort) {
				k_msleep(100);
				zassert_ok(script_abort());
			}
			wait_for_end();
			zassert_equal(report.result, SCRIPT_ABORTED, "%s", names[i]);
			zassert_str_equal(output, "ready\nteardown\n", "%s", names[i]);
			zassert_equal(message[0] == '\0', with_abort, "%s: %s", names[i], message);
		}
	}
}

/* A dead coroutine with an open __close, and no memory for the message of resume() */
ZTEST(script, test_resume_with_full_heap)
{
	expect("local co = coroutine.create(function()\n"
	       "local x <close> = setmetatable({}, {__close = function() while true do end; end})\n"
	       "error('bad') end)\n"
	       "coroutine.resume(co)\n"
	       "local t = {}\n"
	       "pcall(function() while true do t = {t} end; end)\n"
	       "for i = 1, 20 do pcall(coroutine.resume, co) end\n"
	       "t = nil print(coroutine.resume(co))",
	       SCRIPT_DONE, "false\tcannot resume dead coroutine\n", "");
	expect("coroutine.wrap(function() print(coroutine.resume(coroutine.running())) end)()",
	       SCRIPT_DONE, "false\tcannot resume non-suspended coroutine\n", "");
	expect("local co = coroutine.wrap(function(a) return a + coroutine.yield(1) end)\n"
	       "print(co(2), co(3)) co()",
	       SCRIPT_FAILED, "1\t5\n", "test:2: cannot resume dead coroutine");
}
#endif

ZTEST(script, test_finalizer)
{
	expect("setmetatable({}, {__gc = print})", SCRIPT_FAILED, "",
	       "test:1: __gc is not available");
	expect("print(getmetatable(setmetatable({}, {__metatable = 1})))", SCRIPT_DONE, "1\n", "");
	expect("setmetatable(setmetatable({}, {__metatable = 1}), {})", SCRIPT_FAILED, "",
	       "test:1: cannot change a protected metatable");
	expect("print(getmetatable(setmetatable(setmetatable({}, {}), nil)))", SCRIPT_DONE, "nil\n",
	       "");
}

/* The engine looks for main() and teardown() and must not call this function. */
ZTEST(script, test_metatable_of_globals)
{
	expect("setmetatable(_G, {__index = function() error('called') end})", SCRIPT_DONE, "", "");
}

ZTEST(script, test_full_heap)
{
	expect("function teardown() print(#('x'):rep(500)) end\n"
	       "t = {} while true do t = {t} end",
	       SCRIPT_FAILED, "500\n", "test:2: not enough memory");
	zassert_true(report.heap.peak > report.heap.size * 3 / 4);
	expect("s = 'x' while true do s = s .. s end", SCRIPT_FAILED, "",
	       "test:1: not enough memory");

	/* The next script starts with an empty heap. */
	expect("print(1)", SCRIPT_DONE, "1\n", "");
	zassert_true(report.heap.peak < report.heap.size * 3 / 4);
	zassert_equal(report.heap.used, 0, "%zu bytes lost", report.heap.used);
}

ZTEST(script, test_nested_calls)
{
	/* The first error is a stack overflow in the C code, or in Lua. */
	static const char *const nested[] = {
		"function f() return (('x'):gsub('x', f)) end f()",
		"local mt = {} mt.__index = function() return "
		"(('x'):gsub('x', setmetatable({}, mt))) end return setmetatable({}, mt).x",
		"local function f() pcall(f) error('x') end f()",
		"local function f() error('x') end xpcall(f, f) f()",
		"local function f() local x = f() end f()",
		"return (('a'):rep(400)):match(('a?'):rep(400) .. 'b')",
	};

	ARRAY_FOR_EACH(nested, i) {
		start(nested[i]);
		wait_for_end();
		zassert_equal(report.result, SCRIPT_FAILED, "%s", nested[i]);
	}
	expect("print(1)", SCRIPT_DONE, "1\n", "");
}

ZTEST(script, test_removed_functions)
{
	expect("print(load, loadfile, dofile, require, io, os)", SCRIPT_DONE,
	       "nil\tnil\tnil\tnil\tnil\tnil\n", "");
	expect("print(string.dump)", SCRIPT_DONE, "nil\n", "");
	expect("for k in pairs(debug or {}) do assert(k == 'getinfo' or k == 'traceback') end",
	       SCRIPT_DONE, "", "");
}

#if defined(CONFIG_LUA_LIB_DEBUG) && defined(CONFIG_LUA_LIB_COROUTINE)
ZTEST(script, test_getinfo_of_coroutine)
{
	expect("local co = coroutine.create(print)\n"
	       "print(debug.getinfo(co, print, 'S').what, debug.getinfo(1, 'L') ~= nil)\n"
	       "debug.getinfo(co, print, 'L')",
	       SCRIPT_FAILED, "C\ttrue\n", "test:3: the option 'L' does not work with another");
}
#endif

/* Lua takes the memory for a long text directly from the heap. */
ZTEST(script, test_long_texts)
{
	/* This test needs the garbage collection. */
	if (IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF)) {
		ztest_test_skip();
	}

	/* All texts together are much larger than the heap. */
	expect("for i = 1, 2000 do string.format('%s', ('x'):rep(300)) end print('end')",
	       SCRIPT_DONE, "end\n", "");
	expect("for i = 1, 200 do ('x'):rep(3000) end\n"
	       "for i = 1, 200 do table.concat({('x'):rep(1500), i}) end print('end')",
	       SCRIPT_DONE, "end\n", "");

	expect("for i = 1, 2000 do local t = {('x'):rep(300), i} end\n"
	       "local s = '' for i = 1, 500 do s = s .. i; ('x'):rep(100 + i) end print(#s)",
	       SCRIPT_DONE, "1392\n", "");
}

ZTEST(script, test_too_long_text)
{
	expect("print(pcall(string.rep, 'x', 1000000)); ('x'):rep(1000000)", SCRIPT_FAILED,
	       "false\tnot enough memory\n", "test:1: not enough memory");
	expect("local t = {} for i = 1, 2000 do t[i] = ('x' .. i):rep(100) end", SCRIPT_FAILED, "",
	       "test:1: not enough memory");
}
