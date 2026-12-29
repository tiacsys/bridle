/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Limits of Bridle for Lua
 */

#ifndef BRIDLE_LUA_LIMITS_H_
#define BRIDLE_LUA_LIMITS_H_

#include <stdbool.h>
#include <stddef.h>

#include <zephyr/toolchain.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Tell Lua if it must end a long library function
 *
 * With @kconfig{CONFIG_LUA_INTERRUPT}, the application implements this function.
 * Lua calls it often in library functions that can run for a long time. The hooks
 * of Lua do not run in these functions. After the first true, the function must
 * return true until the end of the script.
 *
 * @return true if Lua must raise an error in the current library function. This is
 *         the error "not enough memory", because Lua can raise it with a full heap.
 */
bool lua_interrupted(void);

/**
 * @brief Tell the application about the garbage collector
 *
 * With @kconfig{CONFIG_LUA_GC_TRACE}, the application implements this function. Lua
 * calls it for each step of the garbage collector. A complete collection without
 * interruption, for example with a full heap, is one step. The function must not use Lua.
 *
 * @param begin true at the start of a step, false at its end
 * @param complete At the end of a step: true if the collection is complete
 */
void lua_gc_step(bool begin, bool complete);

struct lua_State;

/**
 * @brief Allow or forbid the emergency collection
 *
 * If the heap is full, Lua runs a complete collection, also after LUA_GCSTOP. Without this
 * collection, the script gets the error "not enough memory". Lua allows it again after
 * each collection that lua_gc() starts. Before such a call, allow it here.
 *
 * @param L Lua state
 * @param on true to allow it
 */
void lua_emergency_gc_set(struct lua_State *L, bool on);

/** @cond INTERNAL_HIDDEN */

/* Limit for nested C calls, now is their current number. */
int lua_nested_calls_limit(unsigned int now);

/* True if a pattern search must end. */
bool lua_pattern_must_end(void);

/* Call lua_gc_step(). */
void lua_gc_trace(struct lua_State *L, int begin);

/* Raise an error if the stack has less free space than the reserve. */
void lua_check_c_stack(struct lua_State *L);

/* Count the steps of a loop. Sometimes check if the loop must end. */
void lua_count_steps(struct lua_State *L, size_t steps);

/*
 * Raise the error "not enough memory", but without a garbage collection. Lua calls
 * no message handler for this error.
 */
FUNC_NORETURN void lua_raise_memory_error(struct lua_State *L);

/*
 * True if the Lua function on the top of the stack uses this text as a constant. The name
 * of a global variable is also a constant. This does not look into nested functions.
 */
bool lua_function_has_text(struct lua_State *L, const char *text);

/** @endcond */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_LUA_LIMITS_H_ */
