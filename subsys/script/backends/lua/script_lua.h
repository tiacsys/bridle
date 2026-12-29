/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_SCRIPT_BACKENDS_LUA_SCRIPT_LUA_H_
#define BRIDLE_SUBSYS_SCRIPT_BACKENDS_LUA_SCRIPT_LUA_H_

#include <lua.h>

/* Open all libraries and functions for scripts. This can raise a Lua error. */
void script_lua_open_libs(lua_State *L);

#endif /* BRIDLE_SUBSYS_SCRIPT_BACKENDS_LUA_SCRIPT_LUA_H_ */
