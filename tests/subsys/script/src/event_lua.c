/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* A service that changes its state in an interrupt */

#include <zephyr/kernel.h>

#include <bridle/script/lua.h>
#include <bridle/script/script.h>

static atomic_t happened;
static bool report_change;

static void expired(struct k_timer *timer)
{
	ARG_UNUSED(timer);

	atomic_set(&happened, 1);
	if (report_change) {
		script_state_changed();
	}
}

static K_TIMER_DEFINE(event_timer, expired, NULL);

/* after(ms, report) starts the timer. */
static int l_after(lua_State *L)
{
	report_change = lua_toboolean(L, 2);
	atomic_clear(&happened);
	k_timer_start(&event_timer, K_MSEC(luaL_checkinteger(L, 1)), K_NO_WAIT);

	return 0;
}

static int l_happened(lua_State *L)
{
	lua_pushboolean(L, atomic_get(&happened));

	return 1;
}

/* Report a change. */
static int l_change(lua_State *L)
{
	ARG_UNUSED(L);

	script_state_changed();

	return 0;
}

/* Block the thread of the engine. The argument is the time in milliseconds. */
static int l_block(lua_State *L)
{
	k_msleep(luaL_checkinteger(L, 1));

	return 0;
}

/* The time in milliseconds */
static int l_now(lua_State *L)
{
	lua_pushinteger(L, k_uptime_get_32());

	return 1;
}

static const luaL_Reg funcs[] = {
	{"after", l_after},       {"block", l_block}, {"change", l_change},
	{"happened", l_happened}, {"now", l_now},     {NULL, NULL},
};

SCRIPT_LUA_LIB_DEFINE(event, funcs);
