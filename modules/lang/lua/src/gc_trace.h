/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The build includes this header before the files of Lua that start the garbage
 * collector: lgc.c for a step, lapi.c and lmem.c for a complete collection.
 */

#ifndef BRIDLE_GC_TRACE_H_
#define BRIDLE_GC_TRACE_H_

#include <lua.h>
#include <lua_limits.h>

#ifndef BRIDLE_GC_TRACE_STEP
#include "lgc.h"

static inline void traced_fullgc(lua_State *L, int emergency)
{
	lua_gc_trace(L, 1);
	luaC_fullgc(L, emergency);
	lua_gc_trace(L, 0);
}

#define luaC_fullgc(L, emergency) traced_fullgc(L, emergency)
#else
/* Lua calls this at the start and at the end of a step. */
#define luai_tracegc(L, begin) lua_gc_trace(L, begin)
#endif

#endif /* BRIDLE_GC_TRACE_H_ */
