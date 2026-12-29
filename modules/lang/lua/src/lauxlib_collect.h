/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The build includes this header before lauxlib.c. The function resizebox() there takes the
 * memory for a long text directly from the allocator. With a full heap, it raises an error
 * and does not collect the garbage first.
 */

#ifndef BRIDLE_LAUXLIB_COLLECT_H_
#define BRIDLE_LAUXLIB_COLLECT_H_

#include <lua.h>

void *lua_alloc_or_collect(lua_State *L, lua_Alloc alloc, void *ud, void *ptr, size_t old_size,
			   size_t new_size);

/* Only resizebox() calls its variable allocf. Other functions use it without a call. */
#define allocf(ud, ptr, old_size, new_size)                                                        \
	lua_alloc_or_collect(L, allocf, ud, ptr, old_size, new_size)

#endif /* BRIDLE_LAUXLIB_COLLECT_H_ */
