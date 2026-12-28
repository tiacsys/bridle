/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Functions of the heater for scripts */

#include <bridle/script/lua.h>

#include "heater.h"

static int l_set(lua_State *L)
{
	if (heater_set(luaL_checkinteger(L, 1)) != 0) {
		return luaL_error(L, "the power must be between 0 and %d", HEATER_POWER_MAX);
	}

	return 0;
}

static int l_get(lua_State *L)
{
	lua_pushinteger(L, heater_get());

	return 1;
}

static const luaL_Reg heater_funcs[] = {
	{"get", l_get},
	{"set", l_set},
	{NULL, NULL},
};

static const struct script_lua_const heater_consts[] = {
	{"OFF", 0},
	{"MAX", HEATER_POWER_MAX},
	{NULL, 0},
};

SCRIPT_LUA_LIB_CONSTS_DEFINE(heater, heater_funcs, heater_consts);
