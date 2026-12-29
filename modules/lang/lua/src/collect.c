/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <lua.h>
#include <lua_limits.h>

#include "lauxlib_collect.h"
#undef lua_gc

#include "lgc.h"
#include "lstate.h"

void lua_emergency_gc_set(lua_State *L, bool on)
{
	G(L)->gcstopem = !on;
}

#ifdef CONFIG_LUA_GC_TRACE
void lua_gc_trace(lua_State *L, int begin)
{
	lua_gc_step(begin != 0, G(L)->gcstate == GCSpause);
}
#endif

/*
 * For all other objects, lmem.c starts an emergency collection. It does not run finalizers,
 * and the buffer of each long text has one. Thus such buffers would fill the heap. Here a
 * normal collection is possible, because only functions of the Lua API call this function.
 */
void *lua_alloc_or_collect(lua_State *L, lua_Alloc alloc, void *ud, void *ptr, size_t old_size,
			   size_t new_size)
{
	void *mem;

	/*
	 * Without this space on the Lua stack, a collection does not run finalizers. With a full
	 * heap, it is too late to get the space.
	 */
	if (new_size > 0) {
		lua_checkstack(L, 2 * LUA_MINSTACK);
	}

	mem = alloc(ud, ptr, old_size, new_size);
	/* See lua_emergency_gc_set(). */
	if (mem != NULL || new_size == 0 || G(L)->gcstopem != 0) {
		return mem;
	}

	/*
	 * The first collection runs the finalizers of old buffers, the second one frees these
	 * buffers. Until then, they can divide the free memory into small parts.
	 */
	for (int i = 0; i < 2 && mem == NULL; i++) {
#ifdef CONFIG_LUA_INTERRUPT
		/* A script that must end gets no memory, also after a collection. */
		if (lua_interrupted()) {
			break;
		}
#endif
		/* In a finalizer, this has no effect. */
		lua_gc(L, LUA_GCCOLLECT);
		mem = alloc(ud, ptr, old_size, new_size);
	}

	return mem;
}

/* LUA_GCSTEP also works after LUA_GCSTOP, and it allows the emergency collection again. */
void lua_collect_after_text(lua_State *L, size_t size)
{
	if (lua_gc(L, LUA_GCISRUNNING) != 0) {
		lua_gc(L, LUA_GCSTEP, size);
	}
}
