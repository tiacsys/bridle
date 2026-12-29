/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief Public API for the Lua functions of a service
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_SCRIPT_LUA_H_
#define BRIDLE_INCLUDE_BRIDLE_SCRIPT_LUA_H_

#include <lua.h>
#include <lauxlib.h>

#include <zephyr/sys/iterable_sections.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Make C functions available to Lua scripts
 * @defgroup script_lua Lua functions of a service
 * @ingroup script
 * @since 4.6
 * @version 0.1.0
 * @{
 */

/** @brief A constant for Lua scripts */
struct script_lua_const {
	/** Name of the constant */
	const char *name;
	/** Value of the constant */
	lua_Integer value;
};

/** @cond INTERNAL_HIDDEN */
struct script_lua_lib {
	const char *name;
	const struct script_lua_const *consts;
	const struct luaL_Reg *funcs;
};
/** @endcond */

/**
 * @brief Register a table of functions and constants
 *
 * @param _name Name of the table in Lua, without quotation marks
 * @param _funcs Array of luaL_Reg, the last entry is {NULL, NULL}
 * @param _consts Array of script_lua_const, the last entry is {NULL, 0}, or NULL
 */
#define SCRIPT_LUA_LIB_CONSTS_DEFINE(_name, _funcs, _consts)                                       \
	static const STRUCT_SECTION_ITERABLE(script_lua_lib, _script_lua_lib_##_name) = {          \
		.name = #_name,                                                                    \
		.funcs = _funcs,                                                                   \
		.consts = _consts,                                                                 \
	}

/**
 * @brief Register a table of functions
 *
 * The functions run in the thread of the engine. The engine cannot interrupt a
 * C function, so a function must not wait.
 *
 * @param _name Name of the table in Lua, without quotation marks
 * @param _funcs Array of luaL_Reg, the last entry is {NULL, NULL}
 */
#define SCRIPT_LUA_LIB_DEFINE(_name, _funcs) SCRIPT_LUA_LIB_CONSTS_DEFINE(_name, _funcs, NULL)

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_SCRIPT_LUA_H_ */
