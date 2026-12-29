/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef TESTS_MODULES_LUA_COMMON_H_
#define TESTS_MODULES_LUA_COMMON_H_

#include <stddef.h>

#include <zephyr/ztest.h>

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

/** The Lua state of the current test. All enabled libraries are open. */
extern lua_State *L;

/** Size of the memory that the current Lua state uses now. */
size_t heap_used(void);

/** Bytecode of BYTECODE_SOURCE for 32-bit integers and floats. */
extern const unsigned char bytecode[];
extern const size_t bytecode_size;

#define BYTECODE_SOURCE "local a, b = ... return a + b, 'sum'"

#define assert_lua_ok(call)                                                                        \
	do {                                                                                       \
		int rc_ = (call);                                                                  \
                                                                                                   \
		zassert_equal(rc_, LUA_OK, "%s", (rc_ == LUA_OK) ? "" : lua_tostring(L, -1));      \
	} while (false)

#endif /* TESTS_MODULES_LUA_COMMON_H_ */
