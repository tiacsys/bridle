/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Functions of the heater for scripts */

#include <bridle/script/lua.h>

#include "heater.h"

/* Lua ignores arguments that a function does not read. Thus reject them here. */
static void check_end(lua_State *L, int last)
{
	luaL_argcheck(L, lua_gettop(L) <= last, last + 1, "too many arguments");
}

static int l_set(lua_State *L)
{
	lua_Integer power = luaL_checkinteger(L, 1);

	check_end(L, 1);
	/* Before the conversion to int, which would change a large value */
	luaL_argcheck(L, power >= 0 && power <= HEATER_POWER_MAX, 1,
		      lua_pushfstring(L, "the power must be between 0 and %d", HEATER_POWER_MAX));
	/* The value is in the range, thus this call cannot fail. */
	(void)heater_set((int)power);

	return 0;
}

static int l_get(lua_State *L)
{
	check_end(L, 0);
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
