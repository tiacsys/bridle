/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* parallel() and spawn() */

#include <stdlib.h>
#include <string.h>

#include "common.h"

/*
 * say(text, n, pause) prints a text n times, with a pause before each line. A tick of
 * mps2/an385 takes 10 ms, thus the pauses differ by at least 30 ms.
 */
#define SAY                                                                                        \
	"local function say(text, n, pause) return function()\n"                                   \
	"for i = 1, n do sleep(pause or 0.05) print(text) end; end; end\n"

ZTEST(script, test_parallel)
{
	expect(SAY "parallel(say('a', 2), say('b', 1, 0.09)) print('end')", SCRIPT_DONE,
	       "a\nb\na\nend\n", "");
	expect("parallel() print('end')", SCRIPT_DONE, "end\n", "");
	expect("parallel(print, 1)", SCRIPT_FAILED, "",
	       "test:1: bad argument #2 to 'parallel' (function expected");

	/* Functions without a wait run one after the other. */
	expect("parallel(function() print(1) print(2) end, function() print(3) end)", SCRIPT_DONE,
	       "1\n2\n3\n", "");
}

ZTEST(script, test_parallel_in_parallel)
{
	expect(SAY "local function ab() parallel(say('a', 1, 0.03), say('b', 1, 0.09)) print('ab') "
		   "end\n"
		   "parallel(ab, say('c', 1, 0.06)) print('end')",
	       SCRIPT_DONE, "a\nc\nb\nab\nend\n", "");
}

/* parallel() remembers that a condition was true, one wait_until() does not. */
ZTEST(script, test_conditions_in_parallel)
{
	expect("local begin = event.now()\n"
	       "local function early() return event.now() < begin + 100 end\n"
	       "local function late() return event.now() >= begin + 200 end\n"
	       "parallel(function() wait_until(early) end, function() wait_until(late) end)",
	       SCRIPT_DONE, "", "");
}

/* A change of a variable wakes a waiting function without a delay. */
ZTEST(script, test_condition_of_other_function)
{
	expect("local ready\n"
	       "parallel(function() wait_until(function() return ready end)\n"
	       "assert(event.now() - ready < 20) end,\n"
	       "function() sleep(0.02) ready = event.now() end)",
	       SCRIPT_DONE, "", "");
}

ZTEST(script, test_error_in_parallel)
{
	/* The error comes at the line with parallel(), and the others stop. */
	expect(SAY "local function bad() sleep(0.08) error('bad') end\n"
		   "parallel(say('a', 9), bad)",
	       SCRIPT_FAILED, "a\n", "test:4: test:3: bad");
	expect(SAY "local function bad() sleep(0.08) error('bad') end\n"
		   "print(pcall(parallel, say('a', 9), bad)) sleep(0.1) print('end')",
	       SCRIPT_DONE, "a\nfalse\ttest:3: bad\nend\n", "");
	expect("local ok, e = pcall(parallel, function() error({code = 7}) end) print(e.code)",
	       SCRIPT_DONE, "7\n", "");

	/* All levels stop. */
	expect(SAY "local function bad() sleep(0.08) error('bad') end\n"
		   "pcall(parallel, bad, function() parallel(say('a', 9), say('b', 9, 0.2)) end)\n"
		   "sleep(0.3)",
	       SCRIPT_DONE, "a\n", "");
	expect("pcall(parallel, function() parallel(error) end) print('end')", SCRIPT_DONE, "end\n",
	       "");
}

ZTEST(script, test_spawn)
{
	/* The function starts when the first one waits. */
	expect(SAY "local h = spawn(say('a', 2)) print(h:finished())\n"
		   "h:join() print(h:finished()) h:join() h:cancel()",
	       SCRIPT_DONE, "false\na\na\ntrue\n", "");
	expect("spawn(1)", SCRIPT_FAILED, "", "test:1: bad argument #1 to 'spawn'");
	expect("spawn(print).join()", SCRIPT_FAILED, "",
	       "test:1: bad argument #1 to 'join' (handle expected");
	expect("print(getmetatable(spawn(print)))", SCRIPT_DONE, "false\n", "");
}

ZTEST(script, test_cancel)
{
	expect(SAY "local h = spawn(say('a', 9)) sleep(0.08) h:cancel()\n"
		   "print(h:finished()) h:join() sleep(0.1) print('end')",
	       SCRIPT_DONE, "a\ntrue\nend\n", "");

	/* The functions in its parallel() end too, a function that waits for it continues. */
	expect(SAY "local h = spawn(function() parallel(say('a', 9), say('b', 9, 0.2)) end)\n"
		   "spawn(function() h:join() print('joined') end)\n"
		   "sleep(0.08) h:cancel() sleep(0.3)",
	       SCRIPT_DONE, "a\njoined\n", "");

	/* A new function in the same place does not belong to the old handle. */
	expect(SAY "local old = spawn(say('a', 9)) old:cancel() local new = spawn(say('b', 1))\n"
		   "old:cancel() print(old:finished()) new:join()",
	       SCRIPT_DONE, "true\nb\n", "");
}

ZTEST(script, test_own_handle)
{
	expect("local h h = spawn(function() h:cancel() end) h:join()", SCRIPT_FAILED, "",
	       "test:1: a function cannot cancel itself");
	expect("local h h = spawn(function() parallel(function() h:cancel() end) end) h:join()",
	       SCRIPT_FAILED, "", "test:1: test:1: a function cannot cancel itself");
	expect("local h h = spawn(function() h:join() end) h:join()", SCRIPT_FAILED, "",
	       "test:1: a function cannot wait for itself");
	expect("local a, b a = spawn(function() b:join() end)\n"
	       "b = spawn(function() a:join() end) a:join()",
	       SCRIPT_FAILED, "", "test:2: all functions wait for each other");
}

ZTEST(script, test_error_in_background)
{
	/* The error ends the script, and the first function cannot catch it. */
	expect("spawn(function() error('bad') end)\n"
	       "pcall(sleep, 0.1) print('not here')",
	       SCRIPT_FAILED, "", "test:1: bad");
	expect("local h = spawn(function() sleep(0.01) error('bad') end)\n"
	       "pcall(h.join, h) print('not here')",
	       SCRIPT_FAILED, "", "test:1: bad");
	expect("function main() spawn(function() error('bad') end) sleep(1) end\n"
	       "function teardown() print('teardown') end",
	       SCRIPT_FAILED, "teardown\n", "test:1: bad");

	/* Also if it started in parallel() */
	expect("pcall(parallel, function() spawn(function() error('bad') end) sleep(1) end)\n"
	       "print('not here')",
	       SCRIPT_FAILED, "", "test:1: bad");

	/* The function catches its error. */
	expect("spawn(function() pcall(error, 'bad') print('caught') end) sleep(0.01)", SCRIPT_DONE,
	       "caught\n", "");

	/* An error after cancel() never happens. */
	expect("local h = spawn(function() sleep(0.05) error('bad') end)\n"
	       "sleep(0.01) h:cancel() sleep(0.1) print('end')",
	       SCRIPT_DONE, "end\n", "");
}

ZTEST(script, test_background_ends_with_step)
{
	expect(SAY "spawn(say('top', 9))\n"
		   "function setup() spawn(say('setup', 9)) sleep(0.08) end\n"
		   "function main() spawn(say('main', 9)) sleep(0.08) end\n"
		   "function teardown() sleep(0.1) print('teardown') end",
	       SCRIPT_DONE, "setup\nmain\nteardown\n", "");
}

ZTEST(script, test_limit)
{
	BUILD_ASSERT(CONFIG_SCRIPT_LUA_MAX_STRANDS == 8);

	expect("local n = 0 local function f() n = n + 1 sleep(0.01) end\n"
	       "parallel(f, f, f, f, f, f, f) print(n)\n"
	       "parallel(f, f, f, f, f, f, f, f)",
	       SCRIPT_FAILED, "7\n", "test:3: more than 8 functions at the same time");
	expect("for i = 1, 8 do spawn(print) end", SCRIPT_FAILED, "",
	       "test:1: more than 8 functions at the same time");
}

/* The highest use depends on the garbage collector, so compare the use after it ran. */
ZTEST(script, test_memory_of_many_functions)
{
	static const char *const rounds[] = {
		"spawn(function() end):join()",
		"spawn(function() sleep(1) end):cancel()",
		"parallel(nothing, nothing)",
		"pcall(parallel, error, function() sleep(1) end)",
	};
	char text[512];

	/* This test needs the garbage collection. */
	if (IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF)) {
		ztest_test_skip();
	}

	ARRAY_FOR_EACH(rounds, i) {
		snprintk(text, sizeof(text),
			 "function nothing() end\n"
			 "local function run(count) for i = 1, count do %s end\n"
			 "collectgarbage() collectgarbage() return collectgarbage('count') end\n"
			 "local before = run(10) local after = run(1000)\n"
			 "if after > before + 0.25 then error(before .. ' ' .. after) end",
			 rounds[i]);
		expect(text, SCRIPT_DONE, "", "");
	}
}

ZTEST(script, test_full_heap_with_many_functions)
{
	/* This test needs the garbage collection. */
	if (IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF)) {
		ztest_test_skip();
	}

	/* No place is lost if the memory is not sufficient for the last function. */
	expect("local t = {} local function f() end\n"
	       "while pcall(parallel, f, f, f, f, f, f, f) do\n"
	       "for i = 1, 5 do t = {t} end; end\n"
	       "for i = 1, 20 do pcall(parallel, f, f, f, f, f, f, f) end\n"
	       "t = nil parallel(f, f, f, f, f, f, f) print('end')",
	       SCRIPT_DONE, "end\n", "");

	/* One function fills the heap. The error ends the others too. */
	expect("local function fill() local t = {} while true do t = {t} end; end\n"
	       "print(pcall(parallel, fill, function() sleep(1000) end))\n"
	       "spawn(fill) sleep(1000)",
	       SCRIPT_FAILED, "false\tnot enough memory\n", "test:1: not enough memory");
	expect("function teardown() parallel(function() sleep(0) print('teardown') end) end\n"
	       "t = {} while true do t = {t} end",
	       SCRIPT_FAILED, "teardown\n", "test:2: not enough memory");
}

/* The engine needs no memory of the script to report an error of its own. */
ZTEST(script, test_engine_error_with_full_heap)
{
	start("local mt = {__close = function() print('close') while true do end; end}\n"
	      "local keep, list, a, b = {}, {}\n"
	      "for i = 1, 300 do list[i] = false end\n"
	      "local function fill() while true do keep = {keep} end; end\n"
	      "local function texts() for i = 1, 300 do list[i] = (100000 + i) .. 'abcdefghijklm' "
	      "end; end\n"
	      "a = spawn(function() b:join() end)\n"
	      "b = spawn(function() sleep(0.01) pcall(fill) pcall(texts) pcall(fill)\n"
	      "for i = 1, 40, 2 do list[i] = false end a:join() end)\n"
	      "local x <close> = setmetatable({}, mt) a:join()");
	wait_for_end();
	zassert_equal(report.result, SCRIPT_FAILED);
	zassert_str_equal(output, "");
	zassert_str_equal(message, "test:9: all functions wait for each other");
}

/* A wait lets all others run, also if there is nothing to wait for. */
ZTEST(script, test_wait_for_nothing)
{
	static const char *const waits[] = {
		"wait_until(function() return true end)",
		"sleep(0)",
		"parallel()",
		"parallel(function() end)",
		"done:join()",
	};
	char text[256];

	/* This test needs the garbage collection. */
	if (IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF)) {
		ztest_test_skip();
	}

	ARRAY_FOR_EACH(waits, i) {
		snprintk(text, sizeof(text),
			 "local done = spawn(function() end)\n"
			 "spawn(function() while true do %s end; end)\n"
			 "for i = 1, 3 do sleep(0.01) print(i) end",
			 waits[i]);
		expect(text, SCRIPT_DONE, "1\n2\n3\n", "");
	}
}

#ifdef CONFIG_LUA_LIB_COROUTINE
#define REFUSED "false\tthis coroutine belongs to the engine\n"

ZTEST(script, test_coroutines)
{
	/* The coroutines of a script are independent of the engine. */
	expect("for i in coroutine.wrap(function() for i = 1, 2 do coroutine.yield(i) end; end) "
	       "do\n"
	       "sleep(0) print(i) end",
	       SCRIPT_DONE, "1\n2\n", "");
	expect("coroutine.wrap(function() sleep(0) end)()", SCRIPT_FAILED, "",
	       "test:1: test:1: sleep() does not work in a coroutine");
	expect("spawn(function() coroutine.yield() end) sleep(0.1)", SCRIPT_FAILED, "",
	       "test:1: coroutine.yield() outside a coroutine");

	/* The coroutine of a function belongs to the engine, but only until its end. */
	expect("print(pcall(coroutine.resume, coroutine.running()))\n"
	       "print(pcall(coroutine.close, coroutine.running()))\n"
	       "print(pcall(coroutine.close))",
	       SCRIPT_DONE, REFUSED REFUSED REFUSED, "");
	expect("local co\n"
	       "local h = spawn(function() co = coroutine.running() sleep(0.03) end)\n"
	       "sleep(0.01) print(pcall(coroutine.resume, co)) print(pcall(coroutine.close, co))\n"
	       "h:join() print(coroutine.status(co), coroutine.close(co))",
	       SCRIPT_DONE, REFUSED REFUSED "dead\ttrue\n", "");
	expect("local co\n"
	       "local h = spawn(function() co = coroutine.running() sleep(1) end)\n"
	       "sleep(0.01) h:cancel() print(coroutine.resume(co))",
	       SCRIPT_DONE, "false\ttest:2: sleep() does not work in a coroutine\n", "");
}

/* The engine gives a function the error of another one, while a third one interferes. */
ZTEST(script, test_resume_in_parallel)
{
	expect("local co\n"
	       "spawn(function() co = coroutine.running()\n"
	       "parallel(function() sleep(0.05) error('bad') end) end)\n"
	       "sleep(0.01) print(pcall(coroutine.resume, co)) sleep(1)",
	       SCRIPT_FAILED, REFUSED, "test:3: test:3: bad");
	expect("local co = coroutine.running()\n"
	       "spawn(function() sleep(0.02) print(pcall(coroutine.resume, co)) end)\n"
	       "print(pcall(parallel, function() sleep(0.05) error('bad') end))\n"
	       "coroutine.yield()",
	       SCRIPT_FAILED, REFUSED "false\ttest:3: bad\n",
	       "test:4: coroutine.yield() outside a coroutine");
	expect("print(pcall(parallel, coroutine.yield))", SCRIPT_DONE,
	       "false\tcoroutine.yield() outside a coroutine\n", "");
}
#endif
