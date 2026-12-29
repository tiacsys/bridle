/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>

#include "common.h"

#define SMALL_STACK_SIZE (IS_ENABLED(CONFIG_NO_OPTIMIZATIONS) ? 12288 : 6144)
#define LARGE_STACK_SIZE 40960

static K_THREAD_STACK_DEFINE(test_stack, LARGE_STACK_SIZE);
static struct k_thread test_thread;
static size_t lowest;

/* Each of these scripts nests calls without an end. */
static const char *const endless[] = {
	"local function f() probe() return pcall(f) end f()",
	"local function f() probe() return (('x'):gsub('x', f)) end return f()",
	"local mt = {} mt.__index = function() probe() return "
	"(('x'):gsub('x', setmetatable({}, mt))) end return setmetatable({}, mt).x",
	"local t = {} setmetatable(t, {__tostring = function() probe() return tostring(t) end}) "
	"return tostring(t)",
	"local function f() probe() table.sort({1, 2, 3}, f) end f()",
	"local function f() probe() return load(f) end f()",
	"local function f() probe() error('x') end return xpcall(f, f)",
	"return (('a'):rep(400)):match(('a?'):rep(400) .. 'b')",
	"local function f() probe() local s = (('a'):rep(400)):match(('a?'):rep(400)) "
	"return pcall(f) end f()",
	"local function f() probe() local s = ('%99.9f %q'):format(-1e30, 'x') "
	"return pcall(f) end f()",
};

static int probe(lua_State *state)
{
	size_t free = (uintptr_t)__builtin_frame_address(0) - k_current_get()->stack_info.start;

	ARG_UNUSED(state);
	lowest = MIN(lowest, free);

	return 0;
}

static void run_script(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	/* The result does not matter. A stack overflow stops the test. */
	(void)(luaL_loadstring(L, p1) == LUA_OK && lua_pcall(L, 0, 0, 0) == LUA_OK);
	lua_settop(L, 0);
}

static void run_with_stack(const char *text, size_t size)
{
	k_thread_create(&test_thread, test_stack, size, run_script, (void *)text, NULL, NULL,
			K_PRIO_PREEMPT(1), 0, K_NO_WAIT);
	zassert_ok(k_thread_join(&test_thread, K_FOREVER));
}

ZTEST(lua, test_stack_reserve)
{
	lua_register(L, "probe", probe);

	/* The sizes differ, so that the limit comes at a different place in a call. */
	for (size_t size = SMALL_STACK_SIZE - 1024; size <= SMALL_STACK_SIZE; size += 64) {
		ARRAY_FOR_EACH(endless, i) {
			lowest = SIZE_MAX;
			run_with_stack(endless[i], size);
			zassert_true(lowest >= CONFIG_LUA_STACK_RESERVE, "%s: %zu bytes free",
				     endless[i], lowest);
		}
	}
}

ZTEST(lua, test_stack_syntax)
{
	static char text[400];

	memset(text, '(', sizeof(text) - 1);
	run_with_stack(text, SMALL_STACK_SIZE);
	memset(text, '{', sizeof(text) - 1);
	text[0] = 'x';
	text[1] = '=';
	run_with_stack(text, SMALL_STACK_SIZE);
}

/* Lua has functions that call themselves for each nested function of a script. */
ZTEST(lua, test_stack_nested_functions)
{
	char text[128];

	for (int depth = 5; depth < 150; depth += 5) {
		snprintk(text, sizeof(text),
			 "load(string.dump(load(('f=function() '):rep(%d) .. (' end'):rep(%d))))",
			 depth, depth);
		for (size_t size = SMALL_STACK_SIZE; size <= LARGE_STACK_SIZE; size += 4096) {
			run_with_stack(text, size);
		}
	}
}
