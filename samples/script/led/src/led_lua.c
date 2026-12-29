/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Functions of the LED for scripts. Times are in seconds. */

#include <zephyr/init.h>

#include <bridle/script/lua.h>
#include <bridle/script/script.h>

#include "led.h"

#define PERIOD_MIN ((lua_Number)LED_PERIOD_MIN_MS / 1000)
#define PERIOD_MAX ((lua_Number)LED_PERIOD_MAX_MS / 1000)

/* Lua ignores arguments that a function does not read. Thus reject them here. */
static void check_end(lua_State *L, int last)
{
	luaL_argcheck(L, lua_gettop(L) <= last, last + 1, "too many arguments");
}

/* A Lua error has the name of the script and the line. */
static int report(lua_State *L, int ret)
{
	if (ret != 0) {
		return luaL_error(L, "the LED does not work (error %d)", ret);
	}

	return 0;
}

static int l_on(lua_State *L)
{
	check_end(L, 0);

	return report(L, led_set(true));
}

static int l_off(lua_State *L)
{
	check_end(L, 0);

	return report(L, led_set(false));
}

static int l_blink(lua_State *L)
{
	lua_Integer count = luaL_checkinteger(L, 1);
	lua_Number period = luaL_checknumber(L, 2);

	check_end(L, 2);
	/*
	 * Check the ranges before the conversions: a large value does not fit in the C
	 * type of the service and would change.
	 */
	luaL_argcheck(L, count >= 1 && count <= LED_BLINKS_MAX, 1,
		      lua_pushfstring(L, "the count must be 1 to %d", LED_BLINKS_MAX));
	/* The casts are necessary: a float becomes a double in a call with "...". */
	luaL_argcheck(L, period >= PERIOD_MIN && period <= PERIOD_MAX, 2,
		      lua_pushfstring(L, "the period must be %f to %f seconds", (double)PERIOD_MIN,
				      (double)PERIOD_MAX));

	return report(L, led_blink((uint32_t)count, (uint32_t)(period * 1000 + (lua_Number)0.5)));
}

/*
 * A question raises an error after a fault. Without this, a script would take a
 * blinking that failed for one that ended. One call gives the state and the error,
 * so that no fault can come between them.
 */
static struct led_state question(lua_State *L)
{
	struct led_state state;

	check_end(L, 0);
	led_get_state(&state);
	(void)report(L, state.error);

	return state;
}

static int l_is_on(lua_State *L)
{
	lua_pushboolean(L, question(L).on);

	return 1;
}

static int l_finished(lua_State *L)
{
	lua_pushboolean(L, question(L).finished);

	return 1;
}

/* clang-format off */
static const luaL_Reg led_funcs[] = {
	{"blink", l_blink},
	{"finished", l_finished},
	{"is_on", l_is_on},
	{"off", l_off},
	{"on", l_on},
	{NULL, NULL},
};
/* clang-format on */

SCRIPT_LUA_LIB_DEFINE(led, led_funcs);

/* A script that waits for the LED continues directly after a change. */
static int led_lua_init(void)
{
	led_set_listener(script_state_changed);

	return 0;
}

SYS_INIT(led_lua_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);
