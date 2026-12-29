/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/sys_heap.h>
#include <zephyr/sys/util.h>

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

#include "run.h"

#include <lua_tests/files.inc>

/* All memory of Lua comes from this heap. */
static char heap_mem[CONFIG_SAMPLE_LUA_TESTS_HEAP_SIZE] __aligned(8);
static struct sys_heap heap;

/* A "small" sys_heap cannot manage a larger buffer. */
BUILD_ASSERT(!IS_ENABLED(CONFIG_SYS_HEAP_SMALL_ONLY) || sizeof(heap_mem) <= 262136,
	     "Set CONFIG_SYS_HEAP_AUTO for a heap of more than 256 KB");

struct run {
	const struct test_file *test;
	bool quiet;
};

size_t test_count(void)
{
	return ARRAY_SIZE(test_files);
}

const struct test_file *test_get(size_t index)
{
	return &test_files[index];
}

static void *heap_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
	ARG_UNUSED(osize);

	if (nsize == 0) {
		sys_heap_free(ud, ptr);
		return NULL;
	}

	return sys_heap_realloc(ud, ptr, nsize);
}

/* Like luaL_loadfile(), which also ignores a first line that starts with '#'. */
static void load_file(lua_State *L, const struct test_file *file)
{
	const char *data = file->data;
	size_t size = file->size;
	const char *chunk = lua_pushfstring(L, "@%s.lua", file->name);

	if (size > 0 && data[0] == '#') {
		while (size > 0 && data[0] != '\n') {
			data++;
			size--;
		}
	}

	if (luaL_loadbuffer(L, data, size, chunk) != LUA_OK) {
		lua_error(L);
	}
	lua_remove(L, -2);
}

static const struct test_file *find_file(const char *name)
{
	ARRAY_FOR_EACH_PTR(test_files, file) {
		if (strcmp(file->name, name) == 0) {
			return file;
		}
	}

	return NULL;
}

/*
 * Replaces require() of Lua. It knows package.loaded, package.preload and the
 * test files.
 */
static int lua_require(lua_State *L)
{
	const char *name = luaL_checkstring(L, 1);

	lua_settop(L, 1);
	luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
	lua_getfield(L, 2, name);
	if (lua_toboolean(L, -1)) {
		return 1;
	}
	lua_pop(L, 1);

	/* Put the loader of the module on the stack. */
	luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);
	if (lua_getfield(L, -1, name) == LUA_TNIL) {
		const struct test_file *file = find_file(name);

		if (file == NULL) {
			return luaL_error(L, "module '%s' not found", name);
		}
		load_file(L, file);
	}

	lua_pushvalue(L, 1);
	lua_call(L, 1, 1);
	if (lua_isnil(L, -1)) {
		lua_pop(L, 1);
		lua_pushboolean(L, 1);
	}
	lua_pushvalue(L, -1);
	lua_setfield(L, 2, name);

	return 1;
}

/* The tables "loaded" and "preload" of the library "package". */
static void open_package(lua_State *L)
{
	lua_createtable(L, 0, 2);
	luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
	lua_setfield(L, -2, "loaded");
	luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);
	lua_setfield(L, -2, "preload");

	/* require("package") must give the same table. */
	luaL_getsubtable(L, LUA_REGISTRYINDEX, LUA_LOADED_TABLE);
	lua_pushvalue(L, -2);
	lua_setfield(L, -2, LUA_LOADLIBNAME);
	lua_pop(L, 1);

	lua_setglobal(L, LUA_LOADLIBNAME);
}

static int lua_os_clock(lua_State *L)
{
	lua_pushnumber(L, (lua_Number)k_uptime_get() / MSEC_PER_SEC);

	return 1;
}

static int lua_os_time(lua_State *L)
{
	lua_pushinteger(L, (lua_Integer)(k_uptime_get() / MSEC_PER_SEC));

	return 1;
}

static int lua_os_getenv(lua_State *L)
{
	luaL_checkstring(L, 1);
	lua_pushnil(L);

	return 1;
}

/* Zephyr has only the "C" locale. */
static int lua_os_setlocale(lua_State *L)
{
	const char *locale = luaL_optstring(L, 1, "");

	if (strcmp(locale, "") == 0 || strcmp(locale, "C") == 0) {
		lua_pushliteral(L, "C");
	} else {
		lua_pushnil(L);
	}

	return 1;
}

/* The few functions of the library "os" that the tests need. */
static int open_os(lua_State *L)
{
	static const luaL_Reg funcs[] = {
		{"clock", lua_os_clock},
		{"getenv", lua_os_getenv},
		{"setlocale", lua_os_setlocale},
		{"time", lua_os_time},
		{NULL, NULL},
	};

	luaL_newlib(L, funcs);

	return 1;
}

static int lua_no_output(lua_State *L)
{
	ARG_UNUSED(L);

	return 0;
}

/* io.stderr:write(), the only function of the library "io" in this sample. */
static int lua_stderr_write(lua_State *L)
{
	for (int i = 2; i <= lua_gettop(L); i++) {
		printk("%s", luaL_checkstring(L, i));
	}

	return 0;
}

/* The file "tracegc.lua" writes a dot for each collection. */
static void open_io(lua_State *L, bool quiet)
{
	lua_createtable(L, 0, 1); /* io */
	lua_createtable(L, 0, 1); /* io.stderr */
	lua_pushcfunction(L, quiet ? lua_no_output : lua_stderr_write);
	lua_setfield(L, -2, "write");
	lua_setfield(L, -2, "stderr");
	lua_setglobal(L, "io");
}

/* Lua calls this function in protected mode. */
static int run_test(lua_State *L)
{
	const struct run *run = lua_touserdata(L, 1);

	luaL_openlibs(L);
	luaL_requiref(L, LUA_OSLIBNAME, open_os, 1);
	lua_pop(L, 1);
	lua_register(L, "require", lua_require);
	open_package(L);
	open_io(L, run->quiet);
	if (run->quiet) {
		lua_register(L, "print", lua_no_output);
	}

	/* The test suite of Lua skips some parts if these values are true. */
	lua_pushboolean(L, 1);
	lua_setglobal(L, "_port"); /* parts that are not portable */
	lua_pushboolean(L, 1);
	lua_setglobal(L, "_soft"); /* parts that need much time or memory */
	lua_pushboolean(L, 1);
	lua_setglobal(L, "_nomsg"); /* messages about skipped parts */

	load_file(L, run->test);
	lua_call(L, 0, 0);

	return 0;
}

void test_run(const struct test_file *test, bool quiet, struct test_result *result)
{
	struct run run = {.test = test, .quiet = quiet};
	struct sys_memory_stats stats;
	const char *message = NULL;
	lua_State *L;

	memset(result, 0, sizeof(*result));
	sys_heap_init(&heap, heap_mem, sizeof(heap_mem));

	L = lua_newstate(heap_alloc, &heap, luaL_makeseed(NULL));
	if (L == NULL) {
		message = "not enough memory for Lua";
	} else {
		lua_pushcfunction(L, run_test);
		lua_pushlightuserdata(L, &run);
		if (lua_pcall(L, 1, 0, 0) == LUA_OK) {
			result->passed = true;
		} else if (lua_type(L, -1) == LUA_TSTRING) {
			message = lua_tostring(L, -1);
		} else {
			message = "error object is not a string";
		}
	}

	if (message != NULL) {
		strncpy(result->message, message, sizeof(result->message) - 1);
		result->message[strcspn(result->message, "\n")] = '\0';
	}

	if (L != NULL) {
		lua_close(L);
	}

	sys_heap_runtime_stats_get(&heap, &stats);
	result->peak = stats.max_allocated_bytes;
}
