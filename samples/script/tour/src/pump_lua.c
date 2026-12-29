/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Functions of the pump for scripts */

#include <errno.h>

#include <zephyr/init.h>

#include <bridle/script/lua.h>
#include <bridle/script/script.h>

#include "pump.h"

static int l_move(lua_State *L)
{
	switch (pump_move(luaL_checkinteger(L, 1))) {
	case 0:
		return 0;
	case -EBUSY:
		return luaL_error(L, "the pump moves");
	default:
		return luaL_error(L, "the volume must be between 1 and %d", PUMP_VOLUME_MAX);
	}
}

static int l_stop(lua_State *L)
{
	ARG_UNUSED(L);

	pump_stop();

	return 0;
}

static int l_finished(lua_State *L)
{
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
