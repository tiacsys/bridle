/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <lua.h>
#include <lauxlib.h>

/* Replaces the function of Lua, which needs fopen(). */
int luaL_loadfilex(lua_State *L, const char *filename, const char *mode)
{
	(void)mode;

	lua_pushfstring(L, "cannot load %s: Lua has no access to files",
			(filename != NULL) ? filename : "stdin");

	return LUA_ERRFILE;
}
