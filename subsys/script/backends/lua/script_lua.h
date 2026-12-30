/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_SCRIPT_BACKENDS_LUA_SCRIPT_LUA_H_
#define BRIDLE_SUBSYS_SCRIPT_BACKENDS_LUA_SCRIPT_LUA_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/sys/util.h>

#include <lua.h>

#include <bridle/script/script.h>

/* A result in addition to those of lua_resume(): the current step must end. */
#define SCRIPT_LUA_INTERRUPTED (-1)

struct script_lua_error {
	/* The coroutine with the error */
	lua_State *co;
	/* A message of the engine, or NULL if the error is on the stack of co */
	const char *text;
};

/* Show the arguments as one line, like print(). The prompt uses it for its results. */
int script_lua_show(lua_State *L);

/* Open all libraries and functions for scripts. This can raise a Lua error. */
void script_lua_open_libs(lua_State *L);

/* Add the functions that wait. This can raise a Lua error. */
void script_lua_open_strands(lua_State *L);

/*
 * Run the function on the top of the stack, and all functions that it starts. The
 * result is LUA_OK, SCRIPT_LUA_INTERRUPTED, or an error. The description of an error is
 * valid until the next call of script_lua_drop_strands().
 */
int script_lua_run(lua_State *L, struct script_lua_error *error);

/* The line that a coroutine runs, 0, or -1 without line numbers. Needs no Lua memory. */
int script_lua_line(lua_State *co);

/* For the status: the script calculates and is in this line. */
void script_lua_calculates(int line);

/* Give all coroutines to the garbage collector. */
void script_lua_drop_strands(lua_State *L);

/*
 * All functions of the script wait until this time in ticks. Use some of the time for the
 * garbage collection.
 */
#ifdef CONFIG_SCRIPT_LUA_GC_WAITING
void script_lua_collect(lua_State *L, int64_t end);
#else
static inline void script_lua_collect(lua_State *L, int64_t end)
{
	ARG_UNUSED(L);
	ARG_UNUSED(end);
}
#endif

/* Call the engine during the script code of a coroutine. */
void script_lua_set_hook(lua_State *co);

/* Run script code. In addition to lua_resume(), it returns SCRIPT_LUA_INTERRUPTED. */
int script_lua_resume(lua_State *co, lua_State *L, int args);

/*
 * Check the table params against the values of the run, and put the values into
 * it. Returns false after an error. This can raise a Lua error for a lack of
 * memory, and then the table has not changed.
 */
#ifdef CONFIG_SCRIPT_PARAMS
bool script_lua_params(lua_State *L, const struct script *script, bool has_main);
#endif

/*
 * Check the header of a compiled script and skip it. If the header does not fit,
 * the function reports the error and returns false. Else *stripped tells if the
 * script has no names and line numbers.
 */
bool script_lua_bytecode(const struct script *script, const char **data, size_t *size,
			 bool *stripped);

#endif /* BRIDLE_SUBSYS_SCRIPT_BACKENDS_LUA_SCRIPT_LUA_H_ */
