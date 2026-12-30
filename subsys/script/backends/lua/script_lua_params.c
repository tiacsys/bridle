/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The table "params" of a script declares its parameters. After the lines outside
 * of all functions, this file checks the table and the values of the run, and then
 * replaces each declaration with its value. After a wrong value, it puts the
 * defaults into the table, for teardown().
 */

#include <math.h>
#include <string.h>

#include <zephyr/sys/util.h>

#include <lua.h>
#include <lauxlib.h>

#include "script_backend.h"
#include "script_lua.h"

/* The stack index of the table params during the check */
static int params_index;

/*
 * The names of the declared parameters, sorted. They point to the keys of the table.
 * Only the thread of the engine uses these variables.
 */
static const char *names[CONFIG_SCRIPT_PARAMS_MAX];
static size_t name_count;
/* For each name, the value of the run, or NULL for the default */
static const struct script_param *given[CONFIG_SCRIPT_PARAMS_MAX];
/* The values for the listeners */
static struct script_param values[CONFIG_SCRIPT_PARAMS_MAX];

/*
 * A name for an error message, without control characters. A longer name ends with
 * "...". The names come from the caller of the start or from the keys of the table.
 */
static const char *clean(const char *name)
{
	static char text[SCRIPT_PARAM_NAME_MAX + sizeof("...")];
	size_t i;

	for (i = 0; i < SCRIPT_PARAM_NAME_MAX && name[i] != '\0'; i++) {
		text[i] = ((uint8_t)name[i] < ' ' || name[i] == 0x7f) ? '?' : name[i];
	}
	strcpy(&text[i], name[i] != '\0' ? "..." : "");

	return text;
}

static bool declaration_fails(const struct script *script, const char *name, const char *reason)
{
	script_fail("%s: params.%s: %s", script->name, clean(name), reason);

	return false;
}

/* A value of the start does not fit. The script and its declaration are right. */
static bool value_fails(const struct script *script, const char *name, const char *reason)
{
	script_refuse("%s: parameter %s: %s", script->name, clean(name), reason);

	return false;
}

/* A name of a parameter is a name in Lua, so that params.name works. */
static bool is_name(const char *name, size_t length)
{
	if (length == 0 || length > SCRIPT_PARAM_NAME_MAX || (name[0] >= '0' && name[0] <= '9')) {
		return false;
	}
	for (size_t i = 0; i < length; i++) {
		char c = name[i];

		if (c != '_' && !(c >= '0' && c <= '9') && !(c >= 'a' && c <= 'z') &&
		    !(c >= 'A' && c <= 'Z')) {
			return false;
		}
	}

	return true;
}

static size_t find(const char *name)
{
	size_t i = 0;

	while (i < name_count && strcmp(names[i], name) != 0) {
		i++;
	}

	return i;
}

/* Read the keys of the table params into the sorted list of names. */
static bool read_names(lua_State *L, const struct script *script)
{
	name_count = 0;
	lua_pushnil(L);
	while (lua_next(L, params_index) != 0) {
		const char *name;
		size_t length;
		size_t i;

		lua_pop(L, 1);
		/* lua_tolstring() would change a number, and lua_next() would fail. */
		if (lua_type(L, -1) != LUA_TSTRING) {
			script_fail("%s: params: each key must be a name", script->name);
			return false;
		}
		name = lua_tolstring(L, -1, &length);
		if (!is_name(name, length)) {
			return declaration_fails(script, name, "not a valid name");
		}
		if (name_count == ARRAY_SIZE(names)) {
			script_fail("%s: params has more than %d parameters", script->name,
				    CONFIG_SCRIPT_PARAMS_MAX);
			return false;
		}
		for (i = name_count; i > 0 && strcmp(names[i - 1], name) > 0; i--) {
			names[i] = names[i - 1];
		}
		names[i] = name;
		name_count++;
	}

	return true;
}

/* Push the field of the table at the index, without metamethods. */
static int push_field(lua_State *L, int index, const char *field)
{
	lua_pushstring(L, field);

	return lua_rawget(L, index);
}

static bool is_finite(lua_State *L, int index)
{
	return lua_isinteger(L, index) || isfinite(lua_tonumber(L, index));
}

/* A number without a fraction that fits into an integer of Lua */
static bool fits_integer(double number)
{
	return number == trunc(number) && number >= (double)LUA_MININTEGER &&
	       number < -(double)LUA_MININTEGER;
}

/* Has the declaration "whole = true"? This needs no memory. */
static bool is_whole(lua_State *L, int declaration)
{
	bool whole = false;

	lua_pushnil(L);
	while (lua_next(L, declaration) != 0) {
		if (lua_type(L, -2) == LUA_TSTRING && strcmp(lua_tostring(L, -2), "whole") == 0) {
			whole = lua_toboolean(L, -1);
		}
		lua_pop(L, 1);
	}

	return whole;
}

static bool has_known_fields(lua_State *L, const struct script *script, const char *name, int index)
{
	static const char *const fields[] = {"unit", "min", "max", "whole", "help"};

	lua_pushnil(L);
	while (lua_next(L, index) != 0) {
		bool known = false;

		lua_pop(L, 1);
		if (lua_isinteger(L, -1)) {
			known = lua_tointeger(L, -1) == 1;
		} else if (lua_type(L, -1) == LUA_TSTRING) {
			for (size_t i = 0; i < ARRAY_SIZE(fields); i++) {
				known = known || strcmp(lua_tostring(L, -1), fields[i]) == 0;
			}
		}
		if (!known) {
			/*
			 * No luaL_tolstring(): it runs a function of the script, for example
			 * __tostring, outside of a coroutine. Such a function cannot be
			 * stopped there.
			 */
			if (lua_type(L, -1) == LUA_TSTRING || lua_type(L, -1) == LUA_TNUMBER) {
				/* A copy, because a number as a key must not change. */
				lua_pushvalue(L, -1);
				script_fail("%s: params.%s: unknown field %s", script->name, name,
					    clean(lua_tostring(L, -1)));
			} else {
				script_fail("%s: params.%s: a field with a %s as name",
					    script->name, name, luaL_typename(L, -1));
			}
			return false;
		}
	}

	return true;
}

/*
 * Push the default, min and max of a declaration. min and max are nil without a
 * limit. The declaration is at the top of the stack. With "whole = true", the
 * default is an integer.
 */
static bool read_declaration(lua_State *L, const struct script *script, const char *name,
			     bool *whole)
{
	static const char *const texts[] = {"unit", "help"};
	static const char *const limits[] = {"min", "max"};
	int declaration = lua_gettop(L);
	int value = declaration + 1;

	*whole = false;
	if (lua_istable(L, declaration)) {
		if (!has_known_fields(L, script, name, declaration)) {
			return false;
		}
		if (lua_rawgeti(L, declaration, 1) == LUA_TNIL) {
			return declaration_fails(script, name, "there is no default");
		}
		for (size_t i = 0; i < ARRAY_SIZE(texts); i++) {
			int type = push_field(L, declaration, texts[i]);

			lua_pop(L, 1);
			if (type != LUA_TNIL && type != LUA_TSTRING) {
				script_fail("%s: params.%s: %s must be a text", script->name, name,
					    texts[i]);
				return false;
			}
		}
		int type = push_field(L, declaration, "whole");

		lua_pop(L, 1);
		if (type != LUA_TNIL && type != LUA_TBOOLEAN) {
			return declaration_fails(script, name, "whole must be true or false");
		}
		*whole = is_whole(L, declaration);
		for (size_t i = 0; i < ARRAY_SIZE(limits); i++) {
			int type = push_field(L, declaration, limits[i]);

			if (type != LUA_TNIL &&
			    (type != LUA_TNUMBER ||
			     (!lua_isinteger(L, -1) && isnan(lua_tonumber(L, -1))))) {
				script_fail("%s: params.%s: %s must be a number", script->name,
					    name, limits[i]);
				return false;
			}
		}
	} else {
		lua_pushvalue(L, declaration);
		lua_pushnil(L);
		lua_pushnil(L);
	}

	switch (lua_type(L, value)) {
	case LUA_TNUMBER:
		if (!is_finite(L, value)) {
			return declaration_fails(script, name,
						 "the default is not a finite number");
		}
		break;
	case LUA_TSTRING:
		/* The texts of struct script_param end at the first zero byte. */
		if (strlen(lua_tostring(L, value)) != lua_rawlen(L, value)) {
			return declaration_fails(script, name, "the default has a zero byte");
		}
		__fallthrough;
	case LUA_TBOOLEAN:
		if (!lua_isnil(L, value + 1) || !lua_isnil(L, value + 2) || *whole) {
			return declaration_fails(script, name,
						 "only a number has min, max and whole");
		}
		return true;
	default:
		return declaration_fails(script, name,
					 "the default must be a number, a text, true or false");
	}

	if (*whole && !lua_isinteger(L, value)) {
		if (!fits_integer(lua_tonumber(L, value))) {
			return declaration_fails(script, name, "the default is not a whole number");
		}
		lua_pushinteger(L, (lua_Integer)lua_tonumber(L, value));
		lua_replace(L, value);
	}

	if (!lua_isnil(L, value + 1) && !lua_isnil(L, value + 2) &&
	    lua_compare(L, value + 2, value + 1, LUA_OPLT)) {
		return declaration_fails(script, name, "min is more than max");
	}
	if (!lua_isnil(L, value + 1) && lua_compare(L, value, value + 1, LUA_OPLT)) {
		return declaration_fails(script, name, "the default is less than min");
	}
	if (!lua_isnil(L, value + 2) && lua_compare(L, value + 2, value, LUA_OPLT)) {
		return declaration_fails(script, name, "the default is more than max");
	}

	return true;
}

static bool check_declarations(lua_State *L, const struct script *script)
{
	for (size_t i = 0; i < name_count; i++) {
		bool whole;

		push_field(L, params_index, names[i]);
		if (!read_declaration(L, script, names[i], &whole)) {
			return false;
		}
		lua_settop(L, params_index);
	}

	return true;
}

/*
 * Push the number of a text that a user typed: an integer or a float. Only decimal
 * numbers: Lua would cut a large hexadecimal number without an error. The text ends
 * with a zero byte.
 */
static const char *push_text_number(lua_State *L, const char *text)
{
	if (strpbrk(text, "xX") != NULL || lua_stringtonumber(L, text) == 0) {
		return "needs a number";
	}

	return is_finite(L, -1) ? NULL : "the number is too large";
}

/* A value for a parameter with "whole = true" */
static const char *push_whole(lua_State *L, const struct script_param *param)
{
	const char *reason;

	switch (param->type) {
	case SCRIPT_PARAM_INTEGER:
		if ((int64_t)(lua_Integer)param->integer != param->integer) {
			return "the number is too large";
		}
		lua_pushinteger(L, (lua_Integer)param->integer);
		return NULL;
	case SCRIPT_PARAM_NUMBER:
		if (!isfinite(param->number)) {
			return "needs a finite number";
		}
		if (param->number != trunc(param->number)) {
			return "needs a whole number";
		}
		if (!fits_integer(param->number)) {
			return "the number is too large";
		}
		lua_pushinteger(L, (lua_Integer)param->number);
		return NULL;
	case SCRIPT_PARAM_UNTYPED:
		reason = push_text_number(L, param->text);
		if (reason == NULL && lua_isinteger(L, -1)) {
			return NULL;
		}
		/* Digits only: a whole number that does not fit into an integer. */
		if (reason == NULL && strpbrk(param->text, ".eE") == NULL) {
			return "the number is too large";
		}
		return "needs a whole number";
	default:
		return "needs a whole number";
	}
}

/*
 * A value for a number. With a default such as 5, a whole value arrives as an integer,
 * so that print() shows it as the default. After a default such as 5.0, each value is a
 * float.
 */
static const char *push_number(lua_State *L, const struct script_param *param, bool integer)
{
	const char *reason;
	double number;

	switch (param->type) {
	case SCRIPT_PARAM_INTEGER:
		if (integer && (int64_t)(lua_Integer)param->integer == param->integer) {
			lua_pushinteger(L, (lua_Integer)param->integer);
		} else {
			lua_pushnumber(L, (lua_Number)param->integer);
		}
		return NULL;
	case SCRIPT_PARAM_NUMBER:
		if (!isfinite(param->number)) {
			return "needs a finite number";
		}
		number = param->number;
		break;
	case SCRIPT_PARAM_UNTYPED:
		reason = push_text_number(L, param->text);
		if (reason != NULL) {
			return reason;
		}
		if (lua_isinteger(L, -1) && integer) {
			return NULL;
		}
		number = lua_tonumber(L, -1);
		lua_pop(L, 1);
		break;
	default:
		return "needs a number";
	}

	if (integer && fits_integer(number)) {
		lua_pushinteger(L, (lua_Integer)number);
	} else if (isfinite((lua_Number)number)) {
		lua_pushnumber(L, (lua_Number)number);
	} else {
		return "the number is too large";
	}

	return NULL;
}

/* Push the value of the run with the type of the default. Returns NULL or a reason. */
static const char *push_value(lua_State *L, const struct script_param *param, int def, bool whole)
{
	switch (lua_type(L, def)) {
	case LUA_TNUMBER:
		return whole ? push_whole(L, param) : push_number(L, param, lua_isinteger(L, def));
	case LUA_TBOOLEAN:
		if (param->type == SCRIPT_PARAM_BOOLEAN) {
			lua_pushboolean(L, param->boolean);
			return NULL;
		}
		if (param->type == SCRIPT_PARAM_UNTYPED &&
		    (strcmp(param->text, "true") == 0 || strcmp(param->text, "false") == 0)) {
			lua_pushboolean(L, param->text[0] == 't');
			return NULL;
		}
		return "needs true or false";
	default:
		if (param->type != SCRIPT_PARAM_TEXT && param->type != SCRIPT_PARAM_UNTYPED) {
			return "needs a text";
		}
		lua_pushstring(L, param->text);
		return NULL;
	}
}

/* Find the parameter for each value of the run. */
static bool match_values(const struct script *script, const struct script_param *run, size_t count)
{
	memset(given, 0, sizeof(given));
	for (size_t i = 0; i < count; i++) {
		size_t found = find(run[i].name);

		if (found == name_count) {
			return value_fails(script, run[i].name, "the script has no such parameter");
		}
		if (given[found] != NULL) {
			return value_fails(script, run[i].name, "given twice");
		}
		given[found] = &run[i];
	}

	return true;
}

/* Put the value of each parameter into the table at the index results. */
static bool check_values(lua_State *L, const struct script *script, int results)
{
	for (size_t i = 0; i < name_count; i++) {
		int value = results + 2;
		bool whole;

		push_field(L, params_index, names[i]);
		/* Again, because a table with weak values can lose a declaration. */
		if (!read_declaration(L, script, names[i], &whole)) {
			return false;
		}
		/* Now the stack has: results, declaration, default, min, max. */
		if (given[i] != NULL) {
			const char *reason = push_value(L, given[i], value, whole);

			if (reason != NULL) {
				return value_fails(script, names[i], reason);
			}
			if (!lua_isnil(L, value + 1) && lua_compare(L, -1, value + 1, LUA_OPLT)) {
				/* A number has no metamethods, so this runs no code. */
				script_refuse("%s: parameter %s: less than the minimum %s",
					      script->name, names[i], lua_tostring(L, value + 1));
				return false;
			}
			if (!lua_isnil(L, value + 2) && lua_compare(L, value + 2, -1, LUA_OPLT)) {
				/* A number has no metamethods, so this runs no code. */
				script_refuse("%s: parameter %s: more than the maximum %s",
					      script->name, names[i], lua_tostring(L, value + 2));
				return false;
			}
		} else {
			lua_pushvalue(L, value);
		}
		lua_rawseti(L, results, i + 1);
		lua_settop(L, results);
	}

	return true;
}

/*
 * Replace each declaration with its value. This needs no memory, so the table is never
 * half changed.
 */
static void put_values(lua_State *L, int results)
{
	lua_pushnil(L);
	while (lua_next(L, params_index) != 0) {
		size_t i = find(lua_tostring(L, -2));

		lua_pop(L, 1);
		lua_pushvalue(L, -1);
		lua_rawgeti(L, results, i + 1);
		lua_rawset(L, params_index);
	}
}

/*
 * After a wrong value, teardown() gets the defaults. The declarations are right. This
 * needs no memory.
 */
static void put_defaults(lua_State *L)
{
	lua_settop(L, params_index);
	lua_pushnil(L);
	while (lua_next(L, params_index) != 0) {
		int declaration = lua_gettop(L);

		/* The short form is the default already. */
		if (lua_istable(L, declaration)) {
			lua_pushvalue(L, declaration - 1);
			lua_rawgeti(L, declaration, 1);
			if (is_whole(L, declaration) && !lua_isinteger(L, -1)) {
				lua_Number number = lua_tonumber(L, -1);

				lua_pop(L, 1);
				lua_pushinteger(L, (lua_Integer)number);
			}
			lua_rawset(L, params_index);
		}
		lua_pop(L, 1);
	}
}

static void report(lua_State *L, const struct script *script, int results)
{
	for (size_t i = 0; i < name_count; i++) {
		struct script_param *value = &values[i];

		value->name = names[i];
		/* The table results keeps the text. */
		switch (lua_rawgeti(L, results, i + 1)) {
		case LUA_TNUMBER:
			if (lua_isinteger(L, -1)) {
				value->type = SCRIPT_PARAM_INTEGER;
				value->integer = lua_tointeger(L, -1);
			} else {
				value->type = SCRIPT_PARAM_NUMBER;
				value->number = lua_tonumber(L, -1);
			}
			break;
		case LUA_TBOOLEAN:
			value->type = SCRIPT_PARAM_BOOLEAN;
			value->boolean = lua_toboolean(L, -1);
			break;
		default:
			value->type = SCRIPT_PARAM_TEXT;
			value->text = lua_tostring(L, -1);
			break;
		}
		lua_pop(L, 1);
	}
	script_params_report(script, values, name_count);
}

bool script_lua_params(lua_State *L, const struct script *script, bool has_main)
{
	const struct script_param *run;
	size_t count;
	int top = lua_gettop(L);
	int results;
	bool success = false;

	run = script_params_of_run(&count);
	name_count = 0;

	lua_pushglobaltable(L);
	push_field(L, lua_gettop(L), "params");
	lua_remove(L, -2);
	params_index = lua_gettop(L);
	results = params_index + 1;

	if (lua_isnil(L, params_index)) {
		success = count == 0 || match_values(script, run, count);
	} else if (!lua_istable(L, params_index)) {
		script_fail("%s: params is not a table", script->name);
	} else if (read_names(L, script) && check_declarations(L, script)) {
		if (name_count > 0 && !has_main) {
			script_fail("%s: params needs a function main()", script->name);
		} else if (match_values(script, run, count)) {
			lua_createtable(L, (int)name_count, 0);
			success = check_values(L, script, results);
			if (success && name_count > 0) {
				put_values(L, results);
				report(L, script, results);
			}
		}
		if (!success) {
			put_defaults(L);
		}
	}
	lua_settop(L, top);

	return success;
}
