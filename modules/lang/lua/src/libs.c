/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/sys/util.h>

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

/* Lua keeps 10 % more levels for the handling of the error, but it rounds down. */
BUILD_ASSERT(CONFIG_LUA_MAX_C_CALLS % 10 == 0, "CONFIG_LUA_MAX_C_CALLS must be a multiple of 10");

/* Replaces the table in linit.c, which needs all libraries of Lua. */
static const struct {
	int mask;
	luaL_Reg lib;
} libs[] = {
	{LUA_GLIBK, {LUA_GNAME, luaopen_base}},
#ifdef CONFIG_LUA_LIB_COROUTINE
	{LUA_COLIBK, {LUA_COLIBNAME, luaopen_coroutine}},
#endif
#ifdef CONFIG_LUA_LIB_DEBUG
	{LUA_DBLIBK, {LUA_DBLIBNAME, luaopen_debug}},
#endif
#ifdef CONFIG_LUA_LIB_MATH
	{LUA_MATHLIBK, {LUA_MATHLIBNAME, luaopen_math}},
#endif
#ifdef CONFIG_LUA_LIB_STRING
	{LUA_STRLIBK, {LUA_STRLIBNAME, luaopen_string}},
#endif
#ifdef CONFIG_LUA_LIB_TABLE
	{LUA_TABLIBK, {LUA_TABLIBNAME, luaopen_table}},
#endif
#ifdef CONFIG_LUA_LIB_UTF8
	{LUA_UTF8LIBK, {LUA_UTF8LIBNAME, luaopen_utf8}},
#endif
};

void luaL_openselectedlibs(lua_State *L, int load, int preload)
{
	luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);

	ARRAY_FOR_EACH_PTR(libs, entry) {
		if ((load & entry->mask) != 0) {
			luaL_requiref(L, entry->lib.name, entry->lib.func, 1);
			lua_pop(L, 1);
		} else if ((preload & entry->mask) != 0) {
			lua_pushcfunction(L, entry->lib.func);
			lua_setfield(L, -2, entry->lib.name);
		}
	}

	lua_pop(L, 1);
}
