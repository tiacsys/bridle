/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The build includes this header before the files of the libraries. Many functions
 * there read a complete text, run the garbage collector, or have a loop over up to
 * LUA_MAXINTEGER elements. No hook runs in such a function, and a script can call
 * many of them between two hooks. Thus each call below checks first if it must end.
 */

#ifndef BRIDLE_CALL_LIMITS_H_
#define BRIDLE_CALL_LIMITS_H_

#include <string.h>

#include <lua.h>
#include <lauxlib.h>
#include <lua_limits.h>

static inline void end_if_interrupted(lua_State *L)
{
	if (lua_interrupted()) {
		lua_raise_memory_error(L);
	}
}

#define lua_arith(L, ...)         (end_if_interrupted(L), lua_arith(L, __VA_ARGS__))
#define lua_compare(L, ...)       (end_if_interrupted(L), lua_compare(L, __VA_ARGS__))
#define lua_gc(L, ...)            (end_if_interrupted(L), lua_gc(L, __VA_ARGS__))
#define lua_rawequal(L, ...)      (end_if_interrupted(L), lua_rawequal(L, __VA_ARGS__))
#define lua_tolstring(L, ...)     (end_if_interrupted(L), lua_tolstring(L, __VA_ARGS__))
#define luaL_checklstring(L, ...) (end_if_interrupted(L), luaL_checklstring(L, __VA_ARGS__))
#define luaL_optlstring(L, ...)   (end_if_interrupted(L), luaL_optlstring(L, __VA_ARGS__))
#define luaL_tolstring(L, ...)    (end_if_interrupted(L), luaL_tolstring(L, __VA_ARGS__))

/* luaconf.h gives these functions another name. */
#undef lua_geti
#undef lua_tointegerx
#undef lua_tonumberx
#undef luaL_checkinteger
#undef luaL_checknumber
#undef luaL_optinteger
#undef luaL_optnumber

#define lua_geti(L, ...)          (end_if_interrupted(L), lua_geti_bridle(L, __VA_ARGS__))
#define lua_tointegerx(L, ...)    (end_if_interrupted(L), lua_tointegerx_bridle(L, __VA_ARGS__))
#define lua_tonumberx(L, ...)     (end_if_interrupted(L), lua_tonumberx_bridle(L, __VA_ARGS__))
#define luaL_checkinteger(L, ...) (end_if_interrupted(L), luaL_checkinteger_bridle(L, __VA_ARGS__))
#define luaL_checknumber(L, ...)  (end_if_interrupted(L), luaL_checknumber_bridle(L, __VA_ARGS__))
#define luaL_optinteger(L, ...)   (end_if_interrupted(L), luaL_optinteger_bridle(L, __VA_ARGS__))
#define luaL_optnumber(L, ...)    (end_if_interrupted(L), luaL_optnumber_bridle(L, __VA_ARGS__))

/*
 * With the option L, lua_getinfo() creates a table with memory of the coroutine L1. With
 * a full heap, this raises an error outside of each protected call, see
 * lcorolib_limits.h. Only ldblib.c calls this function with another coroutine.
 */
static inline int getinfo_or_error(lua_State *L, lua_State *L1, const char *what, lua_Debug *ar)
{
	if (L != L1 && strchr(what, 'L') != NULL) {
		if (what[0] == '>') {
			lua_pop(L1, 1);
		}
		luaL_error(L, "the option 'L' does not work with another coroutine");
	}

	return lua_getinfo(L1, what, ar);
}

#undef lua_getinfo
#define lua_getinfo(L1, what, ar) getinfo_or_error(L, L1, what, ar)

#endif /* BRIDLE_CALL_LIMITS_H_ */
