/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

#include <bridle/script/lua.h>

#include "script_backend.h"
#include "script_lua.h"

/* Write all values on the stack as one line. */
static const char *push_line(lua_State *L)
{
	int count = lua_gettop(L);
	luaL_Buffer line;

	luaL_buffinit(L, &line);
	for (int i = 1; i <= count; i++) {
		if (i > 1) {
			luaL_addchar(&line, '\t');
		}
		luaL_tolstring(L, i, NULL);
		luaL_addvalue(&line);
	}
	luaL_pushresult(&line);

	return lua_tostring(L, -1);
}

static int l_print(lua_State *L)
{
	script_print(push_line(L));

	return 0;
}

int script_lua_show(lua_State *L)
{
	script_output(push_line(L));

	return 0;
}

/*
 * The function of the base library, but without __gc. Lua runs a finalizer
 * without hooks, thus the engine could not interrupt it.
 */
static int l_setmetatable(lua_State *L)
{
	int type = lua_type(L, 2);

	luaL_checktype(L, 1, LUA_TTABLE);
	luaL_argexpected(L, type == LUA_TNIL || type == LUA_TTABLE, 2, "nil or table");

	if (type == LUA_TTABLE) {
		lua_pushliteral(L, "__gc");
		if (lua_rawget(L, 2) != LUA_TNIL) {
			return luaL_error(L, "__gc is not available in scripts");
		}
	}
	if (luaL_getmetafield(L, 1, "__metatable") != LUA_TNIL) {
		return luaL_error(L, "cannot change a protected metatable");
	}

	lua_settop(L, 2);
	lua_setmetatable(L, 1);

	return 1;
}

#ifndef CONFIG_SCRIPT_LUA_GC_AUTOMATIC
/*
 * The function of the base library, but the script cannot change the mode of the engine.
 * The upvalue is the original function.
 */
static int l_collectgarbage(lua_State *L)
{
	const char *what = luaL_optstring(L, 1, "collect");

	if (strcmp(what, "count") == 0 || strcmp(what, "isrunning") == 0) {
		/* These calls change nothing. */
	} else if (IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF)) {
		return luaL_error(L, "the garbage collection is off");
	} else if (strcmp(what, "collect") != 0 && strcmp(what, "step") != 0) {
		return luaL_error(L, "the engine controls the garbage collection");
	}

	return lua_tocfunction(L, lua_upvalueindex(1))(L);
}
#endif

static const luaL_Reg base_funcs[] = {
	{"print", l_print},
	{"setmetatable", l_setmetatable},
	{NULL, NULL},
};

/* A script gets its text only from the engine. */
static const char *const removed[] = {"dofile", "load", "loadfile"};

/* A script cannot load bytecode, thus it does not need string.dump(). */
static const char *const removed_string[] = {"dump"};

/*
 * The other functions of the library debug can prevent the end of a script or can
 * change the variables of C functions.
 */
static const char *const debug_funcs[] = {"getinfo", "traceback"};

static void remove_fields(lua_State *L, const char *const *names, size_t count)
{
	for (size_t i = 0; i < count; i++) {
		lua_pushnil(L);
		lua_setfield(L, -2, names[i]);
	}
}

void script_lua_open_libs(lua_State *L)
{
	/*
	 * A script could prevent its end with coroutines. It has spawn() and parallel()
	 * instead.
	 */
	luaL_openselectedlibs(L, ~LUA_COLIBK, 0);
#ifndef CONFIG_SCRIPT_LUA_GC_AUTOMATIC
	lua_getglobal(L, "collectgarbage");
	lua_pushcclosure(L, l_collectgarbage, 1);
	lua_setglobal(L, "collectgarbage");
#endif

	lua_pushglobaltable(L);
	luaL_setfuncs(L, base_funcs, 0);
	remove_fields(L, removed, ARRAY_SIZE(removed));
	if (lua_getfield(L, -1, LUA_STRLIBNAME) == LUA_TTABLE) {
		remove_fields(L, removed_string, ARRAY_SIZE(removed_string));
	}
	lua_pop(L, 1);
	if (lua_getfield(L, -1, LUA_DBLIBNAME) == LUA_TTABLE) {
		lua_newtable(L);
		ARRAY_FOR_EACH(debug_funcs, i) {
			lua_getfield(L, -2, debug_funcs[i]);
			lua_setfield(L, -2, debug_funcs[i]);
		}
		lua_setfield(L, -3, LUA_DBLIBNAME);
	}
	lua_pop(L, 1);

	script_lua_open_strands(L);

	STRUCT_SECTION_FOREACH(script_lua_lib, lib) {
		lua_newtable(L);
		luaL_setfuncs(L, lib->funcs, 0);
		for (const struct script_lua_const *c = lib->consts; c != NULL && c->name != NULL;
		     c++) {
			lua_pushinteger(L, c->value);
			lua_setfield(L, -2, c->name);
		}
		lua_setfield(L, -2, lib->name);
	}
	lua_pop(L, 1);
}
