/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* A service with functions for scripts. The engine does not know this file. */

#include <bridle/script/lua.h>

static lua_Integer power;

static int l_set(lua_State *L)
{
	power = luaL_checkinteger(L, 1);

	return 0;
}

static int l_get(lua_State *L)
{
	lua_pushinteger(L, power);

	return 1;
}

static const luaL_Reg funcs[] = {
	{"get", l_get},
	{"set", l_set},
	{NULL, NULL},
};

static const struct script_lua_const consts[] = {
	{"HIGH", 100},
	{NULL, 0},
};

SCRIPT_LUA_LIB_CONSTS_DEFINE(heater, funcs, consts);
