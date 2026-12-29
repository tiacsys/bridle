/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>

#include <lua.h>
#include <lauxlib.h>
#include <lua_limits.h>

#include "script_backend.h"
#include "script_lua.h"

/* Kept free during the script, so that teardown() can run with a full heap. */
#define TEARDOWN_HEAP_SIZE 2048

static char heap_mem[CONFIG_SCRIPT_LUA_HEAP_SIZE] __aligned(8);
static struct sys_heap heap;

/* The coroutine with the running code of the script, or NULL if no code runs. */
static lua_State *step;

/* The current step must end. Until then, Lua gets no new memory. */
static bool interrupted;

void script_backend_heap_get(struct script_heap *stats)
{
	struct sys_memory_stats now = {0};

	if (heap.heap != NULL) {
		sys_heap_runtime_stats_get(&heap, &now);
	}

	stats->size = sizeof(heap_mem);
	stats->used = now.allocated_bytes;
	stats->peak = now.max_allocated_bytes;
}

static void hook(lua_State *L, struct lua_Debug *ar);

static bool check_interrupt(uint32_t native_sim_us)
{
	/* The time of native_sim continues only while the CPU waits. */
	if (IS_ENABLED(CONFIG_ARCH_POSIX)) {
		k_busy_wait(native_sim_us);
	}

	if (!interrupted && script_must_end()) {
		interrupted = true;
		if (step != NULL) {
			lua_sethook(step, hook, LUA_MASKCOUNT, 1);
		}
	}

	return interrupted;
}

/*
 * With a full heap, Lua can fail to call the hook, because the hook needs space on
 * the Lua stack. Thus the engine also checks here if the step must end.
 */
static void *heap_alloc(void *ud, void *ptr, size_t osize, size_t nsize)
{
	ARG_UNUSED(ud);

	if (nsize == 0) {
		sys_heap_free(&heap, ptr);
		return NULL;
	}
	if ((ptr == NULL || nsize > osize) && step != NULL && check_interrupt(1)) {
		return NULL;
	}

	return sys_heap_realloc(&heap, ptr, nsize);
}

/* Lua calls this during long functions of its libraries. */
bool lua_interrupted(void)
{
	return step != NULL && check_interrupt(1);
}

/* Keep the line for the status, but not at each call of the hook. */
static void look_at_line(lua_State *L, lua_Debug *ar)
{
#ifdef CONFIG_SCRIPT_STATUS
	static uint32_t instructions;

	instructions += CONFIG_SCRIPT_LUA_HOOK_INTERVAL;
	if (instructions >= CONFIG_SCRIPT_STATUS_INTERVAL) {
		instructions = 0;
		lua_getinfo(L, "l", ar);
		script_lua_calculates(ar->currentline);
	}
#else
	ARG_UNUSED(L);
	ARG_UNUSED(ar);
#endif
}

static int hook_mask(void)
{
	return script_trace_is_on() ? LUA_MASKCOUNT | LUA_MASKLINE : LUA_MASKCOUNT;
}

/*
 * End the current step. The script must not be able to prevent this:
 *
 * - The hook raises an error. If the script catches it, the hook comes again with
 *   the next instruction, until the error leaves the script.
 * - The error is a lack of memory, because Lua does not call the message handler
 *   of the script for it. The handler would run without hooks.
 * - A yield would also end the step. But lua_closethread() does not expect a yield,
 *   and teardown() could then resume a coroutine with a wrong state.
 */
static void hook(lua_State *L, struct lua_Debug *ar)
{
	bool new_line = IS_ENABLED(CONFIG_SCRIPT_TRACE) && ar->event == LUA_HOOKLINE;

	if (check_interrupt(new_line ? 1 : 100)) {
		lua_sethook(L, hook, LUA_MASKCOUNT, 1);
		lua_raise_memory_error(L);
	}

	/*
	 * teardown() can use a coroutine that ran at the end of main(), and another
	 * thread can switch the trace.
	 */
	if (lua_gethookcount(L) != CONFIG_SCRIPT_LUA_HOOK_INTERVAL ||
	    (IS_ENABLED(CONFIG_SCRIPT_TRACE) && lua_gethookmask(L) != hook_mask())) {
		script_lua_set_hook(L);
	}

	/* The listener can be slow, but the next hook checks again if the step must end. */
	if (!new_line) {
		look_at_line(L, ar);
	} else if (script_trace_is_on()) {
		script_trace_line(ar->currentline);
	}
}

/* Some functions on the stack have no line, because they are C functions. */
int script_lua_line(lua_State *co)
{
	lua_Debug ar;

	for (int level = 0; lua_getstack(co, level, &ar) != 0; level++) {
		lua_getinfo(co, "l", &ar);
		if (ar.currentline > 0) {
			return ar.currentline;
		}
	}

	return 0;
}

/* Without a text, the error is on the stack of L. This function needs no Lua memory. */
static void report_error(const struct script *script, lua_State *L, const char *text)
{
	size_t length = strlen(script->name);
	int line;

	if (text == NULL && lua_type(L, -1) == LUA_TSTRING) {
		text = lua_tostring(L, -1);
	}
	if (text == NULL) {
		script_fail("%s: the error is a %s and not a text", script->name,
			    luaL_typename(L, -1));
		return;
	}
	if (strncmp(text, script->name, length) == 0 && text[length] == ':') {
		script_fail("%s", text);
		return;
	}

	/* Some errors come without a line, for example a lack of memory. */
	line = script_lua_line(L);
	if (line > 0) {
		script_fail("%s:%d: %s", script->name, line, text);
	} else {
		script_fail("%s: %s", script->name, text);
	}
}

void script_lua_set_hook(lua_State *co)
{
	lua_sethook(co, hook, hook_mask(), CONFIG_SCRIPT_LUA_HOOK_INTERVAL);
}

int script_lua_resume(lua_State *co, lua_State *L, int args)
{
	int rc = SCRIPT_LUA_INTERRUPTED;
	int results;

	step = co;
	if (IS_ENABLED(CONFIG_SCRIPT_TRACE) && lua_gethookmask(co) != hook_mask()) {
		script_lua_set_hook(co);
	}
	if (!check_interrupt(10)) {
		rc = lua_resume(co, L, args, &results);
	}
	step = NULL;

	if (interrupted) {
		interrupted = false;
		rc = SCRIPT_LUA_INTERRUPTED;
	}

	return rc;
}

/* Run the function on the top of the stack. Returns false if it did not succeed. */
static bool run_step(lua_State *L, const struct script *script)
{
	struct script_lua_error error;
	int rc = script_lua_run(L, &error);

	if (rc != LUA_OK && rc != SCRIPT_LUA_INTERRUPTED) {
		report_error(script, error.co, error.text);
	}
	script_lua_drop_strands(L);

	return rc == LUA_OK;
}

/* Push a global function. This does not run a metamethod of the script. */
static bool push_function(lua_State *L, const char *name)
{
	lua_pushglobaltable(L);
	lua_pushstring(L, name);
	lua_rawget(L, -2);
	lua_remove(L, -2);
	if (!lua_isfunction(L, -1)) {
		lua_pop(L, 1);
		return false;
	}

	return true;
}

struct reader {
	const char *text;
	size_t left;
};

/* Lua reads the text in parts, so that a long text cannot block a stop. */
static const char *read_part(lua_State *L, void *data, size_t *size)
{
	struct reader *reader = data;
	const char *part = reader->text;

	ARG_UNUSED(L);

	*size = script_must_end() ? 0 : MIN(reader->left, 256);
	reader->text += *size;
	reader->left -= *size;

	return part;
}

static bool load(lua_State *L, const struct script *script)
{
	struct reader reader = {.text = script->text, .left = script->size};
	int rc;

	/* Some editors write a byte order mark at the start of UTF-8 text. */
	if (reader.left >= 3 && memcmp(reader.text, "\xef\xbb\xbf", 3) == 0) {
		reader.text += 3;
		reader.left -= 3;
	}

	/* A first line with "#!" is for a PC. Its line end stays, for the line numbers. */
	if (reader.left > 0 && reader.text[0] == '#') {
		while (reader.left > 0 && reader.text[0] != '\n') {
			reader.text++;
			reader.left--;
		}
	}

	lua_pushfstring(L, "@%s", script->name);
	rc = lua_load(L, read_part, &reader, lua_tostring(L, -1), "t");
	if (rc != LUA_OK && !script_must_end()) {
		report_error(script, L, NULL);
	}

	return rc == LUA_OK;
}

static int run_script(lua_State *L)
{
	const struct script *script = lua_touserdata(L, 1);
	bool has_setup;

	script_lua_open_libs(L);
	if (!load(L, script) || !run_step(L, script)) {
		return 0;
	}

	has_setup = push_function(L, "setup");
	if (!push_function(L, "main")) {
		if (has_setup) {
			script_fail("%s: setup() needs a function main()", script->name);
		}
		return 0;
	}
	if (has_setup) {
		lua_insert(L, -2);
		script_status_phase(SCRIPT_PHASE_SETUP);
		if (!run_step(L, script)) {
			return 0;
		}
	}
	script_status_phase(SCRIPT_PHASE_MAIN);
	run_step(L, script);

	return 0;
}

static int run_teardown(lua_State *L)
{
	if (push_function(L, "teardown")) {
		run_step(L, lua_touserdata(L, 1));
	}

	return 0;
}

static void run_protected(lua_State *L, lua_CFunction function, const struct script *script)
{
	lua_pushcfunction(L, function);
	lua_pushlightuserdata(L, (void *)script);
	if (lua_pcall(L, 1, 0, 0) != LUA_OK && !interrupted) {
		report_error(script, L, NULL);
	}
	lua_settop(L, 0);

	/* An error outside of a coroutine leaves run_step() directly. */
	step = NULL;
	interrupted = false;
}

void script_backend_run(const struct script *script)
{
	void *teardown_mem;
	lua_State *L;

	step = NULL;
	interrupted = false;
	sys_heap_init(&heap, heap_mem, sizeof(heap_mem));
	teardown_mem = sys_heap_alloc(&heap, TEARDOWN_HEAP_SIZE);
	L = lua_newstate(heap_alloc, NULL, k_cycle_get_32());
	if (L == NULL) {
		script_fail("%s: not enough memory", script->name);
		return;
	}

	run_protected(L, run_script, script);
	sys_heap_free(&heap, teardown_mem);
	if (script_teardown_begin()) {
		run_protected(L, run_teardown, script);
	}

	lua_close(L);
}
