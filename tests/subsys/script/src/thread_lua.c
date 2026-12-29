/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* A service that uses the coroutines of Lua in C */

#include <bridle/script/lua.h>

/* Run a function in a new coroutine. */
static int l_run(lua_State *L)
{
	lua_State *co = lua_newthread(L);
	int results;
	int rc;

	lua_pushvalue(L, 1);
	lua_xmove(L, co, 1);
	rc = lua_resume(co, L, 0, &results);
	if (rc == LUA_YIELD) {
		return luaL_error(L, "the function did not end");
	}
	if (rc != LUA_OK) {
		lua_xmove(co, L, 1);
		return lua_error(L);
	}

	return 0;
}

static int l_yield(lua_State *L)
{
	return lua_yield(L, 0);
}

static const luaL_Reg funcs[] = {
	{"run", l_run},
	{"yield", l_yield},
	{NULL, NULL},
};

SCRIPT_LUA_LIB_DEFINE(thread, funcs);
