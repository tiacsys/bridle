/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Functions that wait, and functions that run side by side
 *
 * Each step of a script, for example main(), consists of strands. The first strand
 * runs the step itself, parallel() and spawn() add more. A strand is a coroutine of
 * Lua. When it waits, it yields to script_lua_run(). The engine never resumes a
 * strand that it drops, thus the strand has no way to continue.
 *
 * Outside of script_lua_resume(), no code here may use a function that needs memory or
 * raises an error with the coroutine of a strand. Such an error would leave the engine
 * without an end of the strand.
 */

#include <string.h>

#include <zephyr/kernel.h>

#include <lua.h>
#include <lauxlib.h>

#include "script_backend.h"
#include "script_lua.h"

#define HANDLE_TYPE "handle"
#define NEVER       INT64_MAX

/* Checks of a condition in one step, if the services report changes all the time */
#define MAX_CHECKS 10

/* Longer times, for example math.huge, count as this one: 30 years */
#define MAX_SECONDS 1000000000

enum wait {
	/* The strand did not start yet. */
	WAIT_START,
	WAIT_TIME,
	WAIT_CONDITION,
	WAIT_CHILDREN,
	WAIT_JOIN,
	/* The strand yielded, but not in a function of this file. */
	WAIT_UNKNOWN,
};

struct strand {
	/* NULL if this entry is free */
	lua_State *co;
	/* The strand that waits in parallel() for this one, or NULL */
	struct strand *parent;
	/* End of the wait in ticks */
	int64_t deadline;
	uint32_t id;
	/* ID of the strand to wait for */
	uint32_t join_id;
	enum wait wait;
	int children;
	/* Values on the stack of co for the next resume */
	int values;
	/* An error of the engine. Without it, the error is on the stack of co. */
	const char *error;
	/* wait_until() checked its condition, and the wait continues. */
	bool same_wait;
};

/* The first entry is the strand of the step itself. */
static struct strand strands[CONFIG_SCRIPT_LUA_MAX_STRANDS];
static struct strand *current;
static uint32_t last_id;

/* The key of a table that protects the coroutines from the garbage collector */
static const char anchors;

static struct strand *find(uint32_t id)
{
	ARRAY_FOR_EACH_PTR(strands, s) {
		if (s->co != NULL && s->id == id) {
			return s;
		}
	}

	return NULL;
}

/* This function needs no memory. The new value is on the top of the stack. */
static void set_anchor(lua_State *L, struct strand *s)
{
	lua_rawgetp(L, LUA_REGISTRYINDEX, &anchors);
	lua_insert(L, -2);
	lua_rawseti(L, -2, ARRAY_INDEX(strands, s) + 1);
	lua_pop(L, 1);
}

/* End a strand, and the strands that it waits for in parallel() */
static void drop(lua_State *L, struct strand *s)
{
	lua_pushboolean(L, 0);
	set_anchor(L, s);
	s->co = NULL;
	script_status_clear(ARRAY_INDEX(strands, s));

	ARRAY_FOR_EACH_PTR(strands, child) {
		if (child->co != NULL && child->parent == s) {
			drop(L, child);
		}
	}
}

/* What a strand waits for, for the status */
static const char *wait_name(const struct strand *s)
{
	static const char *const names[] = {
		[WAIT_START] = "start",
		[WAIT_TIME] = "sleep",
		[WAIT_CONDITION] = "wait_until",
		[WAIT_CHILDREN] = "parallel",
		[WAIT_JOIN] = "join",
	};

	return names[s->wait];
}

/* The line with the start of a function, or 0 for a C function */
static int get_first_line(lua_State *L, int index)
{
	lua_Debug ar = {0};

	if (IS_ENABLED(CONFIG_SCRIPT_STATUS)) {
		lua_pushvalue(L, index);
		lua_getinfo(L, ">S", &ar);
	}

	/* The lines outside of all functions belong to a function that starts at line 0. */
	return ar.linedefined == 0 ? 1 : MAX(ar.linedefined, 0);
}

/*
 * Start strands for the functions at the stack positions from first to the top.
 * An error leaves no strand behind, because only the first loop needs memory.
 */
static void start(lua_State *L, int first, struct strand *parent)
{
	int count = lua_gettop(L) - first + 1;
	int free = 0;

	ARRAY_FOR_EACH_PTR(strands, s) {
		free += s->co == NULL;
	}
	if (count > free) {
		luaL_error(L, "more than %d functions at the same time",
			   CONFIG_SCRIPT_LUA_MAX_STRANDS);
	}

	luaL_checkstack(L, count + 4, NULL);
	for (int i = 0; i < count; i++) {
		lua_newthread(L);
	}

	for (int i = first; i < first + count; i++) {
		struct strand *s = strands;

		while (s->co != NULL) {
			s++;
		}
		*s = (struct strand){
			.co = lua_tothread(L, i + count),
			.parent = parent,
			.id = ++last_id,
		};
		lua_pushvalue(L, i);
		lua_xmove(L, s->co, 1);
		script_lua_set_hook(s->co);
		lua_pushvalue(L, i + count);
		set_anchor(L, s);
		script_status_set(ARRAY_INDEX(strands, s), get_first_line(L, i), wait_name(s));
	}
	lua_pop(L, count);
}

/* True if the running strand is s, or runs in a parallel() of s */
static bool runs_in(const struct strand *s)
{
	for (const struct strand *p = current; p != NULL; p = p->parent) {
		if (p == s) {
			return true;
		}
	}

	return false;
}

static int l_wait_until(lua_State *L);

/* Raise an error if the function cannot wait here. */
static void check_wait(lua_State *L, const char *name)
{
	lua_Debug ar;

	if (current->co != L) {
		luaL_error(L, "%s() does not work in a coroutine", name);
	}
	if (lua_isyieldable(L)) {
		return;
	}

	for (int level = 1; lua_getstack(L, level, &ar) != 0; level++) {
		lua_CFunction function;

		lua_getinfo(L, "f", &ar);
		function = lua_tocfunction(L, -1);
		lua_pop(L, 1);
		if (function == l_wait_until) {
			luaL_error(L, "a condition cannot call %s()", name);
		}
	}
	luaL_error(L, "%s() cannot wait inside a library function", name);
}

/* The time in ticks after a number of seconds */
static int64_t get_deadline(lua_State *L, int index)
{
	lua_Number seconds = luaL_checknumber(L, index);

	luaL_argcheck(L, seconds >= 0, index, "the time must not be negative");
	if (seconds > MAX_SECONDS) {
		seconds = MAX_SECONDS;
	}

	/* The current tick is not complete, thus one more, as in k_sleep(). */
	return k_uptime_ticks() + 1 + k_us_to_ticks_ceil64((uint64_t)(seconds * 1000000));
}

static int sleep_end(lua_State *L, int status, lua_KContext context)
{
	ARG_UNUSED(status);
	ARG_UNUSED(context);

	check_wait(L, "sleep");

	return 0;
}

static int l_sleep(lua_State *L)
{
	check_wait(L, "sleep");
	current->deadline = get_deadline(L, 1);
	current->wait = WAIT_TIME;

	return lua_yieldk(L, 0, 0, sleep_end);
}

/*
 * The first argument is the condition, the second one the timeout or nil. A service can
 * change its state while the condition runs. Then the parts of the condition were
 * perhaps not true at the same moment, thus check again.
 */
static int check_condition(lua_State *L, int status, lua_KContext context)
{
	bool expired;
	bool is_true;

	ARG_UNUSED(status);
	ARG_UNUSED(context);

	check_wait(L, "wait_until");
	expired = k_uptime_ticks() >= current->deadline;

	for (int i = 0; i < MAX_CHECKS; i++) {
		uint32_t changes = script_changes();

		/* Without a continuation, the condition cannot wait. */
		lua_settop(L, 2);
		lua_pushvalue(L, 1);
		lua_call(L, 0, 1);
		is_true = lua_toboolean(L, -1);
		if (!is_true || changes == script_changes()) {
			break;
		}
	}
	if (is_true) {
		script_lua_calculates(0);
		return 0;
	}
	if (expired) {
		script_lua_calculates(0);
		return luaL_error(L, "timeout after %s s", luaL_tolstring(L, 2, NULL));
	}

	current->same_wait = true;
	current->wait = WAIT_CONDITION;

	return lua_yieldk(L, 0, 0, check_condition);
}

static int l_wait_until(lua_State *L)
{
	check_wait(L, "wait_until");
	luaL_checktype(L, 1, LUA_TFUNCTION);
	lua_settop(L, 2);
	current->deadline = NEVER;
	if (!lua_isnil(L, 2)) {
		luaL_checktype(L, 2, LUA_TTABLE);
		if (lua_getfield(L, 2, "timeout") != LUA_TNIL) {
			if (!lua_isnumber(L, -1) || !(lua_tonumber(L, -1) >= 0)) {
				return luaL_argerror(L, 2, "timeout must be a number of seconds");
			}
			current->deadline = get_deadline(L, -1);
		}
		lua_replace(L, 2);
	}

	/* The others run first, also if the condition is already true. */
	current->wait = WAIT_CONDITION;

	return lua_yieldk(L, 0, 0, check_condition);
}

/* If a function failed, its error is in current->error or on the top of the stack. */
static int parallel_end(lua_State *L, int status, lua_KContext count)
{
	const char *error;

	ARG_UNUSED(status);

	check_wait(L, "parallel");
	error = current->error;
	if (error != NULL) {
		current->error = NULL;
		return luaL_error(L, "%s", error);
	}
	if (lua_gettop(L) == count) {
		return 0;
	}
	if (lua_type(L, -1) == LUA_TSTRING) {
		return luaL_error(L, "%s", lua_tostring(L, -1));
	}

	return lua_error(L);
}

static int l_parallel(lua_State *L)
{
	int count = lua_gettop(L);

	check_wait(L, "parallel");
	for (int i = 1; i <= count; i++) {
		luaL_checktype(L, i, LUA_TFUNCTION);
	}

	start(L, 1, current);
	current->children = count;
	current->wait = WAIT_CHILDREN;

	return lua_yieldk(L, 0, count, parallel_end);
}

static int l_spawn(lua_State *L)
{
	uint32_t *id;

	luaL_checktype(L, 1, LUA_TFUNCTION);
	lua_settop(L, 1);
	id = lua_newuserdatauv(L, sizeof(*id), 0);
	luaL_setmetatable(L, HANDLE_TYPE);
	lua_insert(L, 1);

	start(L, 2, NULL);
	*id = last_id;
	lua_settop(L, 1);

	return 1;
}

static uint32_t check_handle(lua_State *L)
{
	return *(uint32_t *)luaL_checkudata(L, 1, HANDLE_TYPE);
}

static int join_end(lua_State *L, int status, lua_KContext context)
{
	ARG_UNUSED(status);
	ARG_UNUSED(context);

	check_wait(L, "join");

	return 0;
}

static int l_join(lua_State *L)
{
	uint32_t id = check_handle(L);
	const struct strand *s = find(id);

	check_wait(L, "join");
	if (runs_in(s)) {
		return luaL_error(L, "a function cannot wait for itself");
	}

	current->join_id = id;
	current->wait = WAIT_JOIN;

	return lua_yieldk(L, 0, 0, join_end);
}

static int l_cancel(lua_State *L)
{
	struct strand *s = find(check_handle(L));

	if (s == NULL) {
		return 0;
	}
	if (runs_in(s)) {
		return luaL_error(L, "a function cannot cancel itself");
	}
	drop(L, s);

	return 0;
}

static int l_finished(lua_State *L)
{
	lua_pushboolean(L, find(check_handle(L)) == NULL);

	return 1;
}

/* clang-format off */
static const luaL_Reg functions[] = {
	{"parallel", l_parallel},
	{"sleep", l_sleep},
	{"spawn", l_spawn},
	{"wait_until", l_wait_until},
	{NULL, NULL},
};
/* clang-format on */

static const luaL_Reg methods[] = {
	{"cancel", l_cancel},
	{"finished", l_finished},
	{"join", l_join},
	{NULL, NULL},
};

void script_lua_open_strands(lua_State *L)
{
	memset(strands, 0, sizeof(strands));
	last_id = 0;

	lua_createtable(L, ARRAY_SIZE(strands), 0);
	for (size_t i = 1; i <= ARRAY_SIZE(strands); i++) {
		lua_pushboolean(L, 0);
		lua_rawseti(L, -2, i);
	}
	lua_rawsetp(L, LUA_REGISTRYINDEX, &anchors);

	/* Without __metatable, a script could set __gc. */
	luaL_newmetatable(L, HANDLE_TYPE);
	lua_pushboolean(L, 0);
	lua_setfield(L, -2, "__metatable");
	luaL_newlib(L, methods);
	lua_setfield(L, -2, "__index");
	lua_pop(L, 1);

	lua_pushglobaltable(L);
	luaL_setfuncs(L, functions, 0);
	lua_pop(L, 1);
}

static bool is_ready(const struct strand *s)
{
	switch (s->wait) {
	case WAIT_TIME:
		return k_uptime_ticks() >= s->deadline;
	case WAIT_CHILDREN:
		return s->children == 0;
	case WAIT_JOIN:
		return find(s->join_id) == NULL;
	default:
		return true;
	}
}

static int resume(lua_State *L, struct strand *s)
{
	int values = s->values;
	int rc;

	/* During the check of a condition, the function still waits. */
	if (s->wait != WAIT_CONDITION) {
		script_status_set(ARRAY_INDEX(strands, s), 0, NULL);
	}

	s->values = 0;
	s->same_wait = false;
	s->wait = WAIT_UNKNOWN;
	current = s;
	rc = script_lua_resume(s->co, L, values);
	current = NULL;

	if (rc == LUA_YIELD && s->wait == WAIT_UNKNOWN) {
		s->error = "coroutine.yield() outside a coroutine";
		return LUA_ERRRUN;
	}
	if (IS_ENABLED(CONFIG_SCRIPT_STATUS) && rc == LUA_YIELD) {
		script_status_set(ARRAY_INDEX(strands, s), script_lua_line(s->co), wait_name(s));
	}

	return rc;
}

/* A function of parallel() has an error: stop the others and wake the parent. */
static void fail_parent(lua_State *L, struct strand *s)
{
	struct strand *parent = s->parent;

	parent->error = s->error;
	if (s->error == NULL) {
		lua_xmove(s->co, parent->co, 1);
		parent->values = 1;
	}
	parent->children = 0;
	ARRAY_FOR_EACH_PTR(strands, child) {
		if (child->co != NULL && child->parent == parent) {
			drop(L, child);
		}
	}
}

/* Wait until a strand can continue. Returns false if this never happens. */
static bool wait_for_strands(lua_State *L)
{
	int64_t now = k_uptime_ticks();
	int64_t end = NEVER;

	ARRAY_FOR_EACH_PTR(strands, s) {
		if (s->co == NULL) {
			continue;
		}
		if (s->wait == WAIT_CONDITION) {
			end = MIN(end,
				  now + k_ms_to_ticks_ceil64(CONFIG_SCRIPT_LUA_CHECK_INTERVAL_MS));
		}
		if (s->wait == WAIT_CONDITION || s->wait == WAIT_TIME) {
			end = MIN(end, s->deadline);
		}
	}
	if (end == NEVER) {
		return false;
	}
	script_lua_collect(L, end);
	now = k_uptime_ticks();
	if (end > now) {
		script_wait(K_TICKS(MIN(end - now, INT32_MAX)));
	}

	return true;
}

int script_lua_run(lua_State *L, struct script_lua_error *error)
{
	script_lua_drop_strands(L);
	start(L, lua_gettop(L), NULL);
	lua_pop(L, 1);

	while (!script_must_end()) {
		bool changed = false;

		ARRAY_FOR_EACH_PTR(strands, s) {
			int rc;

			if (s->co == NULL || !is_ready(s)) {
				continue;
			}

			rc = resume(L, s);
			changed = changed || !s->same_wait;
			if (rc == LUA_YIELD) {
				continue;
			}
			if (rc == SCRIPT_LUA_INTERRUPTED) {
				return rc;
			}
			if (rc != LUA_OK && s->parent != NULL) {
				fail_parent(L, s);
				continue;
			}
			if (rc != LUA_OK) {
				error->co = s->co;
				error->text = s->error;
				return rc;
			}
			if (s == &strands[0]) {
				return LUA_OK;
			}
			if (s->parent != NULL) {
				s->parent->children--;
			}
			drop(L, s);
		}

		/* A strand that ran can make the condition of another one true. */
		if (!changed && !wait_for_strands(L)) {
			error->co = strands[0].co;
			error->text = "all functions wait for each other";
			return LUA_ERRRUN;
		}
	}

	return SCRIPT_LUA_INTERRUPTED;
}

void script_lua_calculates(int line)
{
	if (current != NULL) {
		script_status_set(ARRAY_INDEX(strands, current), line, NULL);
	}
}

bool script_lua_is_strand(const lua_State *co)
{
	ARRAY_FOR_EACH_PTR(strands, s) {
		if (s->co == co) {
			return true;
		}
	}

	return false;
}

void script_lua_drop_strands(lua_State *L)
{
	current = NULL;
	ARRAY_FOR_EACH_PTR(strands, s) {
		if (s->co != NULL) {
			drop(L, s);
		}
	}
}
