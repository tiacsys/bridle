/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Functions of the pump for scripts */

#include <zephyr/init.h>

#include <bridle/script/lua.h>
#include <bridle/script/script.h>

#include "pump.h"

/* Lua ignores arguments that a function does not read. Thus reject them here. */
static void check_end(lua_State *L, int last)
{
	luaL_argcheck(L, lua_gettop(L) <= last, last + 1, "too many arguments");
}

static int l_move(lua_State *L)
{
	lua_Integer volume = luaL_checkinteger(L, 1);

	check_end(L, 1);
	/* Before the conversion to int, which would change a large value */
	luaL_argcheck(L, volume >= 1 && volume <= PUMP_VOLUME_MAX, 1,
		      lua_pushfstring(L, "the volume must be between 1 and %d", PUMP_VOLUME_MAX));
	if (pump_move((int)volume) != 0) {
		return luaL_error(L, "the pump moves");
	}

	return 0;
}

static int l_stop(lua_State *L)
{
	check_end(L, 0);
	pump_stop();

	return 0;
}

static int l_finished(lua_State *L)
{
	check_end(L, 0);
	lua_pushboolean(L, pump_finished());

	return 1;
}

static const luaL_Reg pump_funcs[] = {
	{"finished", l_finished},
	{"move", l_move},
	{"stop", l_stop},
	{NULL, NULL},
};

SCRIPT_LUA_LIB_DEFINE(pump, pump_funcs);

/* A script that waits for the pump continues directly after the end. */
static int pump_lua_init(void)
{
	pump_set_listener(script_state_changed);

	return 0;
}

SYS_INIT(pump_lua_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
