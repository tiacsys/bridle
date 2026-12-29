/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <lua_limits.h>

#include "common.h"

static int calls_left = -1;

bool lua_interrupted(void)
{
	if (calls_left > 0) {
		calls_left--;
	}

	return calls_left == 0;
}

/* Without the interruption, these scripts need seconds, hours, or years. */
ZTEST(lua, test_interrupt)
{
	static const char *const scripts[] = {
		"return (('a'):rep(60)):match(('a?'):rep(60) .. ('a'):rep(60))",
		"return (('a'):rep(3000)):find(('.-'):rep(20) .. 'b')",
		"return (('a'):rep(6000)):find(('a'):rep(3000) .. 'b', 1, true)",
		"return (('b'):rep(3000)):find('[' .. ('a'):rep(3000) .. 'b]*c')",
		"return table.move({}, 1, 2000000000, 2)",
		"local mt = {__len = function() return 2000000000 end}\n"
		"return table.insert(setmetatable({}, mt), 1, 1)",
		"local mt = {__len = function() return 2000000000 end}\n"
		"return table.remove(setmetatable({}, mt), 1)",
	};

	ARRAY_FOR_EACH(scripts, i) {
		assert_lua_ok(luaL_loadstring(L, scripts[i]));
		calls_left = 1000;
		zassert_not_equal(lua_pcall(L, 0, 0, 0), LUA_OK, "%s", scripts[i]);
		zassert_equal(calls_left, 0, "%s: %s", scripts[i], lua_tostring(L, -1));
		calls_left = -1;
		lua_pop(L, 1);
	}
}

#ifdef CONFIG_LUA_LIB_COROUTINE
static void raise_error(lua_State *co, lua_Debug *ar)
{
	ARG_UNUSED(ar);

	luaL_error(co, "end");
}

/* After the error of a hook, close() must still call the hooks in __close. */
ZTEST(lua, test_close_coroutine_with_hooks)
{
	static const char script[] = "local function forever() while true do end; end\n"
				     "local co = coroutine.create(function()\n"
				     "local x <close> = setmetatable({}, {__close = forever})\n"
				     "forever() end)\n"
				     "return coroutine.resume(co), coroutine.close(co)";

	assert_lua_ok(luaL_loadstring(L, script));
	lua_sethook(L, raise_error, LUA_MASKCOUNT, 1000);
	assert_lua_ok(lua_pcall(L, 0, 2, 0));
	lua_sethook(L, NULL, 0, 0);
	zassert_false(lua_toboolean(L, -2));
	zassert_false(lua_toboolean(L, -1));
}

/* A dead coroutine with an open __close, and no memory for the message of resume() */
ZTEST(lua, test_resume_with_full_heap)
{
	static const char script[] = "local function forever() while true do end; end\n"
				     "local co = coroutine.create(function()\n"
				     "local x <close> = setmetatable({}, {__close = forever})\n"
				     "error('bad') end)\n"
				     "coroutine.resume(co)\n"
				     "local t = {}\n"
				     "pcall(function() while true do t = {t} end; end)\n"
				     "for i = 1, 20 do pcall(coroutine.resume, co) end\n"
				     "t = nil return select(2, coroutine.resume(co))";

	assert_lua_ok(luaL_loadstring(L, script));
	assert_lua_ok(lua_pcall(L, 0, 1, 0));
	zassert_str_equal(lua_tostring(L, -1), "cannot resume dead coroutine");
}

#ifdef CONFIG_LUA_LIB_DEBUG
/* The option L would need memory of the other coroutine, outside of each protected call. */
ZTEST(lua, test_getinfo_of_coroutine)
{
	static const char script[] = "local co = coroutine.create(print)\n"
				     "assert(debug.getinfo(co, print, 'S').what == 'C')\n"
				     "assert(debug.getinfo(1, 'L').activelines)\n"
				     "return select(2, pcall(debug.getinfo, co, print, 'L'))";

	assert_lua_ok(luaL_loadstring(L, script));
	assert_lua_ok(lua_pcall(L, 0, 1, 0));
	zassert_equal(lua_type(L, -1), LUA_TSTRING);
	zassert_str_equal(lua_tostring(L, -1),
			  "the option 'L' does not work with another coroutine");
}
#endif
#endif
