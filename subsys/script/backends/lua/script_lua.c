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
#define TEARDOWN_HEAP_SIZE CONFIG_SCRIPT_LUA_TEARDOWN_HEAP_SIZE

BUILD_ASSERT(TEARDOWN_HEAP_SIZE <= CONFIG_SCRIPT_LUA_HEAP_SIZE / 4,
	     "The memory for teardown() needs a larger heap");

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

#ifdef CONFIG_SCRIPT_REPL
/*
 * If an input fills the heap, the user must still be able to free memory with the next
 * input. Thus the code of an input gets new memory only while this reserve exists. The
 * engine frees the reserve to load the next input.
 */
#define REPL_HEAP_SIZE 4096

static void *repl_reserve;
static bool repl_needs_reserve;

static void repl_free_reserve(void)
{
	sys_heap_free(&heap, repl_reserve);
	repl_reserve = NULL;
	repl_needs_reserve = false;
}

static bool may_grow(void)
{
	if (repl_needs_reserve && repl_reserve == NULL) {
		repl_reserve = sys_heap_alloc(&heap, REPL_HEAP_SIZE);
	}

	return !repl_needs_reserve || repl_reserve != NULL;
}
#else
static bool may_grow(void)
{
	return true;
}
#endif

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
	if ((ptr == NULL || nsize > osize) && step != NULL && (check_interrupt(1) || !may_grow())) {
		return NULL;
	}

	return sys_heap_realloc(&heap, ptr, nsize);
}

/* Lua calls this during long functions of its libraries. */
bool lua_interrupted(void)
{
	return step != NULL && check_interrupt(1);
}

/* Choose how Lua collects. In the prompt, the engine calls this for each input. */
static void set_collector(lua_State *L)
{
	if (!IS_ENABLED(CONFIG_SCRIPT_LUA_GC_AUTOMATIC)) {
		lua_gc(L, LUA_GCSTOP);
	}
	if (IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF)) {
		lua_emergency_gc_set(L, false);
	}
}

/* The current step of the collector runs while the script waits. */
static __maybe_unused bool collects_while_waiting;

#ifdef CONFIG_SCRIPT_STATUS
void lua_gc_step(bool begin, bool complete)
{
	static uint32_t start;

	if (begin) {
		start = k_cycle_get_32();
		return;
	}
	script_status_collection(
		collects_while_waiting ? 0 : k_cyc_to_us_ceil32(k_cycle_get_32() - start),
		complete);
}
#endif

#ifdef CONFIG_SCRIPT_LUA_GC_WAITING
/* The next collection starts when the script used this number of bytes. */
#define COLLECT_AFTER (CONFIG_SCRIPT_LUA_HEAP_SIZE / 16)

/* Work of one step. This value gives the shortest steps. */
#define COLLECT_STEP 32

/* Expected duration of the next step in microseconds */
static uint32_t expected_step;
/* Used bytes of the heap after the last collection, or -1 during a collection */
static int last_use;

/* Lua itself does not count the content of long texts. */
static int heap_use(void)
{
	struct sys_memory_stats now;

	sys_heap_runtime_stats_get(&heap, &now);

	return (int)now.allocated_bytes;
}

static void start_collector(lua_State *L)
{
	expected_step = 0;
	last_use = 0;
	lua_gc(L, LUA_GCPARAM, LUA_GCPSTEPSIZE, COLLECT_STEP);
}

/*
 * After Lua marked all objects, it frees all objects that are newer than the newest one in
 * use, in one step. An object of the engine keeps this step short.
 */
static int add_object(lua_State *L)
{
	static const char key;

	lua_newuserdatauv(L, 0, 0);
	lua_rawsetp(L, LUA_REGISTRYINDEX, &key);

	return 0;
}

/*
 * A step of the collector has no interruption, and nobody knows its duration before it
 * ran. Thus the engine expects the duration of the longest step. Each wait that is too
 * short reduces this value, because the reason for a long step can be gone, for example a
 * large table or another thread.
 */
static bool has_time(int64_t end)
{
	/* The current tick is not complete. */
	int64_t ticks = end - k_uptime_ticks() - 1;

	if (ticks <= 0) {
		return false;
	}
	if (k_ticks_to_us_floor64(ticks) <= expected_step) {
		expected_step -= expected_step / 4;
		return false;
	}

	return true;
}

static void collect_step(lua_State *L, int64_t end)
{
	uint32_t start = k_cycle_get_32();
	uint32_t duration;

	last_use = lua_gc(L, LUA_GCSTEP, 0) != 0 ? heap_use() : -1;
	duration = k_cyc_to_us_ceil32(k_cycle_get_32() - start);
	expected_step = MAX(expected_step, duration);
	if (k_uptime_ticks() > end || script_wait_is_over()) {
		script_status_collection(duration, false);
	}
}

void script_lua_collect(lua_State *L, int64_t end)
{
	if (script_wait_is_over() || (last_use >= 0 && heap_use() < last_use + COLLECT_AFTER) ||
	    !has_time(end)) {
		return;
	}

	collects_while_waiting = true;
	/*
	 * If there is no memory for the object, the step is only longer. A complete collection
	 * for this object would take too much time.
	 */
	lua_emergency_gc_set(L, false);
	lua_pushcfunction(L, add_object);
	if (lua_pcall(L, 0, 0, 0) != LUA_OK) {
		lua_pop(L, 1);
	}
	lua_emergency_gc_set(L, true);
	do {
		collect_step(L, end);
	} while (last_use < 0 && has_time(end) && !script_wait_is_over());
	collects_while_waiting = false;
}
#else
static void start_collector(lua_State *L)
{
	ARG_UNUSED(L);
}
#endif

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
 * - A yield would also end the step. But it is not possible in a function that a
 *   library calls, for example in table.sort().
 */
static void hook(lua_State *L, struct lua_Debug *ar)
{
	bool new_line = IS_ENABLED(CONFIG_SCRIPT_TRACE) && ar->event == LUA_HOOKLINE;

	if (check_interrupt(new_line ? 1 : 100)) {
		lua_sethook(L, hook, LUA_MASKCOUNT, 1);
		lua_raise_memory_error(L);
	}

	/*
	 * A service can use a coroutine of its own again in teardown(), and another thread
	 * can switch the trace.
	 */
	if (lua_gethookcount(L) != CONFIG_SCRIPT_LUA_HOOK_INTERVAL ||
	    (IS_ENABLED(CONFIG_SCRIPT_TRACE) && lua_gethookmask(L) != hook_mask())) {
		script_lua_set_hook(L);
	}

	/* The listener can be slow, but the next hook checks again if the step must end. */
	if (!new_line) {
		look_at_line(L, ar);
	} else if (script_trace_is_on() && ar->currentline > 0) {
		script_trace_line(ar->currentline);
	}
}

/* Some functions on the stack have no line, because they are C functions. */
int script_lua_line(lua_State *co)
{
	lua_Debug ar;

	for (int level = 0; lua_getstack(co, level, &ar) != 0; level++) {
		lua_getinfo(co, "Sl", &ar);
		if (ar.currentline > 0) {
			return ar.currentline;
		}
		if (*ar.what != 'C') {
			/* A compiled script without line numbers */
			return -1;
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
	/* A compiled script without line numbers has no name for Lua. */
	if (strncmp(text, "?:?: ", 5) == 0) {
		text += 5;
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

/* Number of bytes that Lua reads at once from a text */
#define READ_PART 256

struct reader {
	const char *text;
	size_t left;
	/* Number of bytes of one part */
	size_t part;
};

/* Lua reads the text in parts, so that a long text cannot block a stop. */
static const char *read_part(lua_State *L, void *data, size_t *size)
{
	struct reader *reader = data;
	const char *part = reader->text;

	ARG_UNUSED(L);

	*size = script_must_end() ? 0 : MIN(reader->left, reader->part);
	reader->text += *size;
	reader->left -= *size;

	return part;
}

static bool load(lua_State *L, const struct script *script)
{
	struct reader reader = {.text = script->text, .left = script->size, .part = READ_PART};
	const char *mode = "t";
	int rc;

#ifdef CONFIG_SCRIPT_LUA_BYTECODE
	/* No text of a script starts with this byte. */
	if (reader.left > 0 && reader.text[0] == '\x1b') {
		bool stripped;

		if (!script_lua_bytecode(script, &reader.text, &reader.left, &stripped)) {
			return false;
		}
		mode = "b";
		/*
		 * Lua can use the code and the long strings where they are, and needs
		 * less memory. The bytecode must be aligned and in one part for this.
		 * Not without line numbers: Lua 5.5 then reads outside of the bytecode
		 * for the line of an error.
		 */
		if (!stripped && IS_ALIGNED(reader.text, sizeof(uint32_t))) {
			mode = "bB";
			reader.part = reader.left;
		}
	}
#endif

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
	rc = lua_load(L, read_part, &reader, lua_tostring(L, -1), mode);
	if (rc != LUA_OK && !script_must_end()) {
		report_error(script, L, NULL);
	}

	return rc == LUA_OK;
}

#ifndef CONFIG_SCRIPT_PARAMS
/* A script with parameters would get its declarations as values. */
static bool script_lua_params(lua_State *L, const struct script *script, bool has_main)
{
	bool declared;

	ARG_UNUSED(has_main);

	lua_pushglobaltable(L);
	lua_pushliteral(L, "params");
	declared = lua_rawget(L, -2) == LUA_TTABLE;
	lua_pop(L, 2);
	if (declared) {
		script_fail("%s: params needs CONFIG_SCRIPT_PARAMS", script->name);
	}

	return !declared;
}
#endif

static int run_script(lua_State *L)
{
	const struct script *script = lua_touserdata(L, 1);
	bool has_setup;
	bool has_main;

	script_lua_open_libs(L);
	if (!load(L, script) || !run_step(L, script)) {
		return 0;
	}

	has_main = push_function(L, "main");
	if (has_main) {
		lua_pop(L, 1);
	}
	if (!script_lua_params(L, script, has_main)) {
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

#ifdef CONFIG_SCRIPT_REPL
#define SYNTAX_END "<eof>"

struct input {
	const char *start;
	struct reader rest;
};

static const char *read_input(lua_State *L, void *data, size_t *size)
{
	struct input *input = data;
	const char *start = input->start;

	if (start != NULL) {
		input->start = NULL;
		*size = strlen(start);
		return start;
	}

	return read_part(L, &input->rest, size);
}

/* Push the function of an input, or an error. An expression returns its values. */
static int load_input(lua_State *L, const char *text, size_t size)
{
	struct input input = {.start = "return ",
			      .rest = {.text = text, .left = size, .part = READ_PART}};
	int rc = lua_load(L, read_input, &input, "=input", "t");

	if (rc == LUA_ERRSYNTAX) {
		lua_pop(L, 1);
		input = (struct input){.rest = {.text = text, .left = size, .part = READ_PART}};
		rc = lua_load(L, read_input, &input, "=input", "t");
	}

	return rc;
}

/* Lua reports an error at the end of the text if more lines can correct it. */
static bool is_incomplete(lua_State *L, int rc)
{
	const char *text = rc == LUA_ERRSYNTAX ? lua_tostring(L, -1) : NULL;
	size_t end = strlen(SYNTAX_END);
	size_t length = text != NULL ? strlen(text) : 0;

	return length >= end && strcmp(&text[length - end], SYNTAX_END) == 0;
}

/* The argument is the number of nested calls. */
static int nest(lua_State *L)
{
	int count = lua_tointeger(L, 1);

	if (count > 0) {
		lua_pushcfunction(L, nest);
		lua_pushinteger(L, count - 1);
		lua_call(L, 1, 0);
	}

	return 0;
}

static int print_results(lua_State *L, int rc, lua_KContext context)
{
	ARG_UNUSED(rc);
	ARG_UNUSED(context);

	if (lua_gettop(L) > 0) {
		luaL_checkstack(L, 1, NULL);
		lua_pushcfunction(L, script_lua_show);
		lua_insert(L, 1);
		lua_call(L, lua_gettop(L) - 1, 0);
	}

	return 0;
}

/* The upvalue is the function of the input. */
static int call_input(lua_State *L)
{
	/* From here on, some calls of the input need no new memory. */
	luaL_checkstack(L, 2 * LUA_MINSTACK, NULL);
	lua_pushcfunction(L, nest);
	lua_pushinteger(L, 5);
	lua_call(L, 1, 0);
	repl_needs_reserve = true;

	lua_pushvalue(L, lua_upvalueindex(1));
	lua_callk(L, 0, LUA_MULTRET, 0, print_results);

	return print_results(L, LUA_OK, 0);
}

static void print_error(lua_State *L, const char *text)
{
	if (text == NULL && lua_type(L, -1) == LUA_TSTRING) {
		text = lua_tostring(L, -1);
	}
	script_output(text != NULL ? text : "the error is not a text");
}

/* The argument is the function of the input. The result is true if there was no error. */
static int run_input(lua_State *L)
{
	struct script_lua_error error;
	int rc;

	lua_pushcclosure(L, call_input, 1);
	rc = script_lua_run(L, &error);
	if (rc != LUA_OK && rc != SCRIPT_LUA_INTERRUPTED) {
		print_error(error.co, error.text);
	}
	script_lua_drop_strands(L);
	lua_pushboolean(L, rc == LUA_OK);

	return 1;
}

/* Load the script, but do not call its functions. The result is true for success. */
static int open_repl(lua_State *L)
{
	const struct script *script = lua_touserdata(L, 1);
	bool success = true;

	script_lua_open_libs(L);
	if (script->text != NULL) {
		if (!load(L, script)) {
			return 0;
		}
		/* A script without main() would already do its work here. */
		success = lua_function_has_text(L, "main");
		if (success && !run_step(L, script) && !script_repl_cancelled()) {
			return 0;
		}
		success = success && (script_repl_cancelled() || push_function(L, "main"));
		if (!success) {
			script_fail("%s: the prompt needs a function main()", script->name);
		} else if (!script_repl_cancelled() && !script_lua_params(L, script, true)) {
			return 0;
		}
	}
	lua_pushboolean(L, success);

	return 1;
}

/* Call a C function with one argument, and return its result. */
static bool call_protected(lua_State *L, const struct script *script)
{
	int rc = lua_pcall(L, 1, 1, 0);
	bool success = rc == LUA_OK && lua_toboolean(L, -1);

	if (rc != LUA_OK && !interrupted) {
		if (script != NULL) {
			report_error(script, L, NULL);
		} else {
			print_error(L, NULL);
		}
	}
	lua_settop(L, 0);
	step = NULL;
	interrupted = false;

	return success;
}

static void run_repl(lua_State *L, const struct script *script)
{
	bool more = false;
	const char *text;
	size_t size;

	lua_pushcfunction(L, open_repl);
	lua_pushlightuserdata(L, (void *)script);
	if (!call_protected(L, script)) {
		return;
	}

	script_status_phase(SCRIPT_PHASE_REPL);
	while (true) {
		int rc;

		text = script_repl_read(more, "lua> ", "...> ", &size);
		if (text == NULL) {
			break;
		}

		rc = load_input(L, text, size);
		more = is_incomplete(L, rc);
		if (!more) {
			if (rc != LUA_OK) {
				print_error(L, NULL);
				script_repl_lock();
			} else {
				lua_pushcfunction(L, run_input);
				lua_insert(L, 1);
				if (!call_protected(L, NULL)) {
					script_repl_drop_input();
				}
			}
		}

		lua_settop(L, 0);
		repl_free_reserve();
		lua_emergency_gc_set(L, true);
		lua_gc(L, LUA_GCCOLLECT);
		set_collector(L);
	}
}
#endif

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
	start_collector(L);
	set_collector(L);

#ifdef CONFIG_SCRIPT_REPL
	repl_reserve = NULL;
	repl_needs_reserve = false;
	if (script_repl_is_open()) {
		run_repl(L, script);
	} else {
		run_protected(L, run_script, script);
	}
#else
	run_protected(L, run_script, script);
#endif
	sys_heap_free(&heap, teardown_mem);
	if (script_teardown_begin()) {
		run_protected(L, run_teardown, script);
	}

	lua_close(L);
}
