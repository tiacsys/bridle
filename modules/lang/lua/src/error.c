/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdarg.h>

#include <lua.h>

#include "ldo.h"

/*
 * Replaces lua_pushvfstring() in lauxlib.c. With a full heap, that function pushes
 * nothing and returns NULL. luaL_error() of Lua 5.5.1 does not check this and then
 * takes the values of other code from the Lua stack.
 */
const char *lua_pushvfstring_or_throw(lua_State *L, const char *format, va_list args)
{
	const char *text = lua_pushvfstring(L, format, args);

	if (text == NULL) {
		luaD_throw(L, LUA_ERRMEM);
	}

	return text;
}
