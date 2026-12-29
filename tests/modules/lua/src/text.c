/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include "common.h"

static int run(const char *text)
{
	int rc = luaL_loadstring(L, text);

	return (rc == LUA_OK) ? lua_pcall(L, 0, 1, 0) : rc;
}

static void expect_true(const char *expression)
{
	lua_pushfstring(L, "return %s", expression);
	assert_lua_ok(run(lua_tostring(L, -1)));
	zassert_true(lua_toboolean(L, -1), "%s", expression);
	lua_pop(L, 2);
}

static void expect_error(const char *text, int rc, const char *message)
{
	zassert_equal(run(text), rc, "%s", text);
	zassert_not_null(strstr(lua_tostring(L, -1), message), "%s", lua_tostring(L, -1));
	lua_pop(L, 1);
}

static int add_one(lua_State *state)
{
	lua_pushinteger(state, luaL_checkinteger(state, 1) + 1);

	return 1;
}

ZTEST(lua, test_call_both_ways)
{
	lua_register(L, "add_one", add_one);
	assert_lua_ok(run("function twice(x) return 2 * add_one(x) end"));

	lua_getglobal(L, "twice");
	lua_pushinteger(L, 20);
	assert_lua_ok(lua_pcall(L, 1, 1, 0));
	zassert_equal(lua_tointeger(L, -1), 42);

	expect_error("add_one('x')", LUA_ERRRUN, "number expected, got string");
}

ZTEST(lua, test_integers)
{
	if (IS_ENABLED(CONFIG_LUA_INTEGER_64BIT)) {
		expect_true("0x7fffffff + 1 > 0");
		expect_true("9223372036854775807 + 1 < 0");
		expect_true("9223372036854775807 .. '' == '9223372036854775807'");
	} else {
		expect_true("2147483647 + 1 == -2147483647 - 1");
		expect_true("1 << 32 == 0");
	}
}

ZTEST(lua, test_floats)
{
	expect_true("1 / 4 == 0.25");
	expect_true("7 // 2.0 == 3.0");
	/* 24 bits of a float are not sufficient for this number */
	expect_true(IS_ENABLED(CONFIG_LUA_FLOAT_64BIT) ? "16777216.0 + 1.0 == 16777217.0"
						       : "16777216.0 + 1.0 == 16777216.0");

	expect_true("tonumber(tostring(1 / 3)) == 1 / 3");
}

/* The C library of the target must not change how Lua reads numbers. */
ZTEST(lua, test_not_a_number)
{
	/* picolibc reads most of these texts as numbers. */
	static const char *const texts[] = {
		"0x",  "0X",      " 0x",   "-0x",    "00x2", "0.x",    "0.0x1",   ".0x",
		"0x.", "0x.p1",   "0xp1",  "0xg",    "0x1p", "0x1p+",  "1e",      "1e+",
		"00x", "-00x1p2", "0x0x1", "0x00x1", "0x0x", "-0X00x", "0x0.0x1",
	};

	ARRAY_FOR_EACH(texts, i) {
		lua_getglobal(L, "tonumber");
		lua_pushstring(L, texts[i]);
		assert_lua_ok(lua_pcall(L, 1, 1, 0));
		zassert_true(lua_isnil(L, -1), "tonumber(\"%s\")", texts[i]);
		lua_pop(L, 1);

		lua_pushfstring(L, "return load('return %s')", texts[i]);
		assert_lua_ok(run(lua_tostring(L, -1)));
		zassert_true(lua_isnil(L, -1), "load(\"return %s\")", texts[i]);
		lua_pop(L, 2);
	}
}

/* These texts are numbers, and must stay numbers. */
ZTEST(lua, test_numbers_from_text)
{
	expect_true("tonumber('0x10') == 16 and tonumber(' -0x10 ') == -16");
	expect_true("tonumber('0x.8') == 0.5 and tonumber('0X1P4') == 16.0");
	expect_true("tonumber('0x1.8p1') == 3.0 and tonumber('-0x.8') == -0.5");
	expect_true("tonumber('00') == 0 and tonumber('007') == 7");
	expect_true("tonumber('0.0') == 0.0 and tonumber('0e5') == 0.0");
	expect_true("tonumber('00.5') == 0.5 and tonumber('.0') == 0.0");
	expect_true("1 / tonumber('-0.0') < 0");
}

ZTEST(lua, test_conversions)
{
	if (IS_ENABLED(CONFIG_LUA_NUMBER_TO_STRING)) {
		expect_true("'a' .. 1 == 'a1'");
	} else {
		expect_error("return 'a' .. 1", LUA_ERRRUN, "attempt to concatenate");
	}

	if (IS_ENABLED(CONFIG_LUA_STRING_TO_NUMBER)) {
		expect_true("-'10' == -10");
	} else {
		expect_error("return -'10'", LUA_ERRRUN, "attempt to perform arithmetic");
	}
}

ZTEST(lua, test_compatibility)
{
	if (IS_ENABLED(CONFIG_LUA_COMPAT)) {
		assert_lua_ok(run("global = 1"));
		expect_true("math.pow(2, 3) == 8");
	} else {
		expect_error("global = 1", LUA_ERRSYNTAX, "expected near '='");
	}
}

ZTEST(lua, test_errors)
{
	expect_error("x = = 1", LUA_ERRSYNTAX, "unexpected symbol near '='");
	expect_error("\nerror('stop')", LUA_ERRRUN, ":2: stop");
	expect_error("local t = nil; t.x = 1", LUA_ERRRUN, "attempt to index a nil value");
}

ZTEST(lua, test_script_name)
{
	char name[2 * CONFIG_LUA_SCRIPT_NAME_SIZE] = "=";
	lua_Debug ar;

	memset(&name[1], 'n', sizeof(name) - 2);
	assert_lua_ok(luaL_loadbuffer(L, "return 1", 8, name));
	zassert_true(lua_getinfo(L, ">S", &ar));
	zassert_equal(sizeof(ar.short_src), CONFIG_LUA_SCRIPT_NAME_SIZE);
	zassert_equal(strlen(ar.short_src), CONFIG_LUA_SCRIPT_NAME_SIZE - 1);
}

ZTEST(lua, test_out_of_memory)
{
	expect_error("local t = {} while true do t = {t} end", LUA_ERRMEM, "not enough memory");

	/* The same state is still usable. */
	expect_true("1 + 1 == 2");
}

/* The first text makes the heap small. All others together are much larger than the rest. */
ZTEST(lua, test_long_texts)
{
	Z_TEST_SKIP_IFNDEF(CONFIG_LUA_LIB_STRING);

	assert_lua_ok(run("local big = ('x'):rep(20000)\n"
			  "for i = 1, 2000 do string.format('%s', ('x'):rep(300)) end\n"
			  "return #big"));
	expect_error("return ('x'):rep(1000000)", LUA_ERRMEM, "not enough memory");
}

ZTEST(lua, test_nested_c_calls)
{
	char text[CONFIG_LUA_MAX_C_CALLS + 1];

	memset(text, '(', sizeof(text) - 1);
	text[sizeof(text) - 1] = '\0';
	expect_error(text, LUA_ERRRUN, "C stack overflow");
}

ZTEST(lua, test_captures)
{
	Z_TEST_SKIP_IFNDEF(CONFIG_LUA_LIB_STRING);

	expect_true("('key=value'):match('(%w+)=(%w+)') == 'key'");
	expect_true("('%5.2f'):format(3.14159) == ' 3.14'");
}

/* This state uses malloc() and not the heap of the other tests. */
ZTEST(lua, test_newstate_with_malloc)
{
	lua_State *own = luaL_newstate();

	zassert_not_null(own);
	luaL_openlibs(own);
	zassert_equal(luaL_dostring(own, "return 6 * 7"), LUA_OK);
	zassert_equal(lua_tointeger(own, -1), 42);
	lua_close(own);
}

ZTEST(lua, test_pattern_limit)
{
	char text[CONFIG_LUA_MAX_C_CALLS + 1];
	char pattern[2 * sizeof(text)];

	Z_TEST_SKIP_IFNDEF(CONFIG_LUA_LIB_STRING);

	memset(text, 'a', sizeof(text));
	for (size_t i = 0; i < sizeof(pattern); i += 2) {
		pattern[i] = 'a';
		pattern[i + 1] = '?';
	}

	lua_getglobal(L, LUA_STRLIBNAME);
	lua_getfield(L, -1, "find");
	lua_pushlstring(L, text, sizeof(text));
	lua_pushlstring(L, pattern, sizeof(pattern));
	zassert_equal(lua_pcall(L, 2, 1, 0), LUA_ERRRUN);
	zassert_not_null(strstr(lua_tostring(L, -1), "pattern too complex"));
}

#if !defined(CONFIG_LUA_INTEGER_64BIT) && !defined(CONFIG_LUA_FLOAT_64BIT)
struct dump {
	unsigned char data[256];
	size_t size;
};

static int write_bytecode(lua_State *state, const void *data, size_t size, void *ud)
{
	struct dump *dump = ud;

	ARG_UNUSED(state);

	if (size > sizeof(dump->data) - dump->size) {
		return 1;
	}
	if (size > 0) {
		memcpy(&dump->data[dump->size], data, size);
		dump->size += size;
	}

	return 0;
}

/* The array in main.c is what Lua makes from its source. */
ZTEST(lua, test_bytecode_is_current)
{
	struct dump dump = {0};

	assert_lua_ok(luaL_loadstring(L, BYTECODE_SOURCE));
	zassert_equal(lua_dump(L, write_bytecode, &dump, 1), 0);

	if (dump.size != bytecode_size || memcmp(dump.data, bytecode, bytecode_size) != 0) {
		TC_PRINT("Lua makes this bytecode:\n");
		for (size_t i = 0; i < dump.size; i++) {
			TC_PRINT("0x%02x,%s", dump.data[i], (i % 15 == 14) ? "\n" : " ");
		}
		TC_PRINT("\n");
		ztest_test_fail();
	}
}
#endif
