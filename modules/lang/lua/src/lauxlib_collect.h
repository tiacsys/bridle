/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The build includes this header before lauxlib.c. The function resizebox() there takes the
 * memory for a long text directly from the allocator. With a full heap, it raises an error
 * and does not collect the garbage first. The function luaL_pushresult() starts a step of
 * the collector, also if the application stopped it.
 */

#ifndef BRIDLE_LAUXLIB_COLLECT_H_
#define BRIDLE_LAUXLIB_COLLECT_H_

#include <lua.h>

void *lua_alloc_or_collect(lua_State *L, lua_Alloc alloc, void *ud, void *ptr, size_t old_size,
			   size_t new_size);

/* Only resizebox() calls its variable allocf. Other functions use it without a call. */
#define allocf(ud, ptr, old_size, new_size)                                                        \
	lua_alloc_or_collect(L, allocf, ud, ptr, old_size, new_size)

void lua_collect_after_text(lua_State *L, size_t size);

/* Only luaL_pushresult() calls lua_gc(). Another number of arguments gives an error. */
#define lua_gc(L, what, size) lua_collect_after_text(L, size)

#endif /* BRIDLE_LAUXLIB_COLLECT_H_ */
