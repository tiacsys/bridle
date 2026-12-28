/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>
#include <zephyr/sys/sys_heap.h>

#include <lua.h>
#include <lauxlib.h>
#include <lualib.h>

static const char hello_lua[] = {
#include <hello.lua.inc>
};

/* All memory of Lua comes from this heap. */
static char heap_mem[32 * 1024] __aligned(8);
static struct sys_heap heap;

static void *lua_heap_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
	ARG_UNUSED(osize);

	if (nsize == 0) {
		sys_heap_free(ud, ptr);
		return NULL;
	}

	return sys_heap_realloc(ud, ptr, nsize);
}

/* A C function for the script: it returns one string. */
static int lua_board(lua_State *L)
{
	lua_pushstring(L, CONFIG_BOARD_TARGET);

	return 1;
}

/* Lua calls this function in protected mode, see lua_pcall() in main(). */
static int run_script(lua_State *L)
{
	luaL_openlibs(L);
	lua_register(L, "board", lua_board);

	/* Load the script and run it. It defines the function greet(). */
	if (luaL_loadbuffer(L, hello_lua, sizeof(hello_lua), "=hello.lua") != LUA_OK) {
		return lua_error(L);
	}
	lua_call(L, 0, 0);

	/* Call greet() with one argument. It returns one value. */
	lua_getglobal(L, "greet");
	lua_pushstring(L, "Zephyr");
	lua_call(L, 1, 1);
	printk("%s\n", luaL_checkstring(L, -1));

	return 0;
}

/* Needs CONFIG_SYS_HEAP_RUNTIME_STATS. */
static void print_memory_use(void)
{
	struct sys_memory_stats stats;

	sys_heap_runtime_stats_get(&heap, &stats);
	printk("Lua used at most %zu bytes\n", stats.max_allocated_bytes);
}

int main(void)
{
	lua_State *L;

	sys_heap_init(&heap, heap_mem, sizeof(heap_mem));

	L = lua_newstate(lua_heap_alloc, &heap, luaL_makeseed(NULL));
	if (L == NULL) {
		printk("Not enough memory for Lua\n");
		return 0;
	}

	lua_pushcfunction(L, run_script);
	if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
		printk("Lua error: %s\n", lua_tostring(L, -1));
	}

	lua_close(L);
	print_memory_use();

	return 0;
}
