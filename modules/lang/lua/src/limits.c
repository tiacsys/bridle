/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>

#include <lua.h>
#include <lauxlib.h>
#include <lua_limits.h>

#include "ldo.h"

#ifdef CONFIG_LUA_STACK_CHECK

#ifdef CONFIG_LUA_LIB_STRING
#define CAPTURES_SIZE (CONFIG_LUA_MAX_CAPTURES * 2 * sizeof(void *))
#else
#define CAPTURES_SIZE 0
#endif

/* Without optimization, each function needs much more space on the stack. */
#define FRAMES_SIZE ((IS_ENABLED(CONFIG_NO_OPTIMIZATIONS) ? 384 : 128) * sizeof(void *))

/*
 * One level of nested calls needs less than this value. Thus Lua sees the first
 * limit below before the second one.
 */
#define LEVEL_SIZE (FRAMES_SIZE + CONFIG_LUA_BUFFER_SIZE + CAPTURES_SIZE)

static size_t stack_free(void)
{
	uintptr_t here = (uintptr_t)__builtin_frame_address(0);

	return here - k_current_get()->stack_info.start;
}

/*
 * Lua compares the number of nested calls with the result:
 *
 * - The number is equal: Lua raises the error "C stack overflow".
 * - The number is more than 10 % larger: Lua ends the handling of an error.
 */
int lua_nested_calls_limit(unsigned int now)
{
	size_t free = stack_free();

	if (free < CONFIG_LUA_STACK_RESERVE) {
		return now / 2;
	}
	if (free < CONFIG_LUA_STACK_RESERVE + LEVEL_SIZE) {
		return MIN(now, CONFIG_LUA_MAX_C_CALLS);
	}

	return CONFIG_LUA_MAX_C_CALLS;
}

void lua_check_c_stack(lua_State *L)
{
	if (stack_free() < CONFIG_LUA_STACK_RESERVE) {
		luaL_error(L, "C stack overflow");
	}
}

#endif /* CONFIG_LUA_STACK_CHECK */

#ifdef CONFIG_LUA_INTERRUPT

void lua_count_steps(lua_State *L, size_t steps)
{
	/* Several threads can use this variable. A wrong value does no harm. */
	static size_t count;

	count += steps + 1;
	if (count > 256) {
		count = 0;
		if (lua_interrupted()) {
			lua_raise_memory_error(L);
		}
	}
}

void lua_raise_memory_error(lua_State *L)
{
	luaD_throw(L, LUA_ERRMEM);
}

#endif /* CONFIG_LUA_INTERRUPT */

bool lua_pattern_must_end(void)
{
#ifdef CONFIG_LUA_STACK_CHECK
	if (stack_free() < CONFIG_LUA_STACK_RESERVE) {
		return true;
	}
#endif
#ifdef CONFIG_LUA_INTERRUPT
	if (lua_interrupted()) {
		return true;
	}
#endif

	return false;
}
