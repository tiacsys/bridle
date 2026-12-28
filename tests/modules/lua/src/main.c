/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>
#include <zephyr/ztest_error_hook.h>

#include "common.h"

static char heap_mem[48 * 1024] __aligned(8);
static struct sys_heap heap;
static bool heap_is_full;

lua_State *L;

/* If this array is out of date, test_bytecode_is_current prints a new one. */
const unsigned char bytecode[] = {
	0x1b, 0x4c, 0x75, 0x61, 0x55, 0x00, 0x19, 0x93, 0x0d, 0x0a, 0x1a, 0x0a, 0x04, 0x88, 0xa9,
	0xff, 0xff, 0x04, 0x78, 0x56, 0x34, 0x12, 0x04, 0x88, 0xa9, 0xff, 0xff, 0x04, 0x00, 0x40,
	0xb9, 0xc3, 0x01, 0x00, 0x00, 0x00, 0x01, 0x04, 0x07, 0x00, 0x53, 0x00, 0x00, 0x00, 0x50,
	0x00, 0x00, 0x03, 0x22, 0x01, 0x00, 0x01, 0x2e, 0x00, 0x01, 0x06, 0x83, 0x01, 0x00, 0x00,
	0x46, 0x01, 0x03, 0x01, 0x46, 0x01, 0x01, 0x01, 0x01, 0x04, 0x04, 0x73, 0x75, 0x6d, 0x00,
	0x01, 0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
};
const size_t bytecode_size = sizeof(bytecode);

static void *lua_heap_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
	if (nsize == 0) {
		sys_heap_free(ud, ptr);
		return NULL;
	}

	if (heap_is_full && (ptr == NULL || nsize > osize)) {
		return NULL;
	}

	return sys_heap_realloc(ud, ptr, nsize);
}

size_t heap_used(void)
{
	struct sys_memory_stats stats;

	sys_heap_runtime_stats_get(&heap, &stats);

	return stats.allocated_bytes;
}

static void before(void *fixture)
{
	ARG_UNUSED(fixture);

	sys_heap_init(&heap, heap_mem, sizeof(heap_mem));
	L = lua_newstate(lua_heap_alloc, &heap, 1);
	zassert_not_null(L);
	luaL_openlibs(L);
}

static void after(void *fixture)
{
	ARG_UNUSED(fixture);

	lua_close(L);
	zassert_equal(heap_used(), 0, "Lua did not free all its memory");
}

ZTEST(lua, test_same_configuration)
{
	luaL_Buffer buf;

	/* Lua compares the size of the numbers in the library and in this file. */
	luaL_checkversion(L);
	zassert_equal(sizeof(lua_Integer), IS_ENABLED(CONFIG_LUA_INTEGER_64BIT) ? 8 : 4);
	zassert_equal(sizeof(lua_Number), IS_ENABLED(CONFIG_LUA_FLOAT_64BIT) ? 8 : 4);

	luaL_buffinit(L, &buf);
	zassert_equal(buf.size, CONFIG_LUA_BUFFER_SIZE);
	zassert_equal(sizeof(buf.init), CONFIG_LUA_BUFFER_SIZE);
	luaL_pushresult(&buf);
}

ZTEST(lua, test_libraries)
{
	static const struct {
		const char *name;
		bool enabled;
	} libs[] = {
		{LUA_GNAME, true},
		{LUA_STRLIBNAME, IS_ENABLED(CONFIG_LUA_LIB_STRING)},
		{LUA_TABLIBNAME, IS_ENABLED(CONFIG_LUA_LIB_TABLE)},
		{LUA_MATHLIBNAME, IS_ENABLED(CONFIG_LUA_LIB_MATH)},
		{LUA_UTF8LIBNAME, IS_ENABLED(CONFIG_LUA_LIB_UTF8)},
		{LUA_COLIBNAME, IS_ENABLED(CONFIG_LUA_LIB_COROUTINE)},
		{LUA_DBLIBNAME, IS_ENABLED(CONFIG_LUA_LIB_DEBUG)},
		{LUA_IOLIBNAME, false},
		{LUA_OSLIBNAME, false},
		{LUA_LOADLIBNAME, false},
	};

	ARRAY_FOR_EACH_PTR(libs, lib) {
		int type = lua_getglobal(L, lib->name);

		zassert_equal(type, lib->enabled ? LUA_TTABLE : LUA_TNIL, "library %s", lib->name);
	}
}

ZTEST(lua, test_selected_libraries)
{
	lua_State *own = lua_newstate(lua_heap_alloc, &heap, 1);

	zassert_not_null(own);

	luaL_openselectedlibs(own, LUA_GLIBK, LUA_STRLIBK);
	zassert_equal(lua_getglobal(own, "print"), LUA_TFUNCTION);
	zassert_equal(lua_getglobal(own, LUA_STRLIBNAME), LUA_TNIL);
	zassert_equal(lua_getglobal(own, LUA_TABLIBNAME), LUA_TNIL);

	/* The second mask makes a library available without opening it. */
	lua_getfield(own, LUA_REGISTRYINDEX, LUA_PRELOAD_TABLE);
	zassert_equal(lua_getfield(own, -1, LUA_STRLIBNAME),
		      IS_ENABLED(CONFIG_LUA_LIB_STRING) ? LUA_TFUNCTION : LUA_TNIL);
	lua_close(own);
}

static int fail_with_full_heap(lua_State *state)
{
	luaL_Buffer buf;

	/* luaL_error() uses this text and finds it without new memory. */
	lua_pushliteral(state, "");
	luaL_buffinitsize(state, &buf, CONFIG_LUA_BUFFER_SIZE + 1);
	heap_is_full = true;

	return luaL_error(state, "this message needs memory");
}

ZTEST(lua, test_error_with_full_heap)
{
	int rc;

	lua_pushcfunction(L, fail_with_full_heap);
	rc = lua_pcall(L, 0, 0, 0);
	heap_is_full = false;
	zassert_equal(rc, LUA_ERRMEM, "%s", lua_tostring(L, -1));
}

ZTEST(lua, test_no_files)
{
	static const char *const message = "cannot load x.lua: Lua has no access to files";

	zassert_equal(luaL_loadfile(L, "x.lua"), LUA_ERRFILE);
	zassert_str_equal(lua_tostring(L, -1), message);

	/* dofile() raises the error */
	lua_getglobal(L, "dofile");
	lua_pushstring(L, "x.lua");
	zassert_equal(lua_pcall(L, 1, 0, 0), LUA_ERRRUN);
	zassert_str_equal(lua_tostring(L, -1), message);

	/* loadfile() returns nil and the message */
	lua_getglobal(L, "loadfile");
	lua_pushstring(L, "x.lua");
	assert_lua_ok(lua_pcall(L, 1, 2, 0));
	zassert_true(lua_isnil(L, -2));
	zassert_str_equal(lua_tostring(L, -1), message);
}

ZTEST(lua, test_bytecode)
{
	int rc = luaL_loadbufferx(L, (const char *)bytecode, bytecode_size, "=sum", "b");

	if (IS_ENABLED(CONFIG_LUA_INTEGER_64BIT) || IS_ENABLED(CONFIG_LUA_FLOAT_64BIT)) {
		zassert_equal(rc, LUA_ERRSYNTAX);
		zassert_not_null(strstr(lua_tostring(L, -1), "mismatch"), "%s",
				 lua_tostring(L, -1));
		return;
	}

	assert_lua_ok(rc);
	lua_pushinteger(L, 40);
	lua_pushinteger(L, 2);
	assert_lua_ok(lua_pcall(L, 2, 2, 0));
	zassert_equal(lua_tointeger(L, -2), 42);
	zassert_str_equal(lua_tostring(L, -1), "sum");
}

#if defined(CONFIG_LUA_API_CHECKS) && defined(CONFIG_ZTEST_ASSERT_HOOK)
/* The C library of the host ends the program, so this test needs picolibc. */
ZTEST(lua, test_api_check)
{
	Z_TEST_SKIP_IFNDEF(CONFIG_PICOLIBC);

	ztest_set_assert_valid(true);
	lua_pop(L, 1);
	zassert_unreachable("Lua accepted a wrong call");
}
#endif

ZTEST_SUITE(lua, NULL, NULL, before, after, NULL);
