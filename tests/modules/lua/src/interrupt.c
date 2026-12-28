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
