/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Parameters for scripts */

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "common.h"

/* The values that the listener got, for example "count:i=3 label:t=x " */
static char seen[512];
static int calls;

static void save_params(const struct script *script, const struct script_param *params,
			size_t count)
{
	size_t used = 0;

	ARG_UNUSED(script);

	calls++;
	for (size_t i = 0; i < count && used < sizeof(seen); i++) {
		const struct script_param *param = &params[i];

		used += snprintk(&seen[used], sizeof(seen) - used, "%s:", param->name);
		if (param->type == SCRIPT_PARAM_INTEGER) {
			used += snprintk(&seen[used], sizeof(seen) - used, "i=%lld ",
					 param->integer);
		} else if (param->type == SCRIPT_PARAM_NUMBER) {
			used += snprintk(&seen[used], sizeof(seen) - used, "n=%d/1000 ",
					 (int)(param->number * 1000));
		} else if (param->type == SCRIPT_PARAM_BOOLEAN) {
			used += snprintk(&seen[used], sizeof(seen) - used, "b=%d ", param->boolean);
		} else {
			used += snprintk(&seen[used], sizeof(seen) - used, "t=%s ", param->text);
		}
	}
}

SCRIPT_LISTENER_PARAMS_DEFINE(test_params, save_params);

#define ALL_TYPES                                                                                  \
	"params = {\n"                                                                             \
	"  volume = { 5, unit = 'ml', min = 1, max = 5, help = 'Liquid' },\n"                      \
	"  rate = { 0.5, min = 0, max = 10 },\n"                                                   \
	"  label = 'test',\n"                                                                      \
	"  heat = true,\n"                                                                         \
	"}\n"

#define MAIN                                                                                       \
	"function main()\n"                                                                        \
	"  print(params.volume, params.rate, params.label, params.heat)\n"                         \
	"end\n"

static void run_values(const char *text, const struct script_param *params, size_t count)
{
	static struct script script = {.name = "test"};

	script.text = text;
	script.size = strlen(text);
	output[0] = '\0';
	seen[0] = '\0';
	calls = 0;
	zassert_ok(script_start_params(&script, params, count, NULL));
	wait_for_end();
}

/* The console of QEMU takes ASCII only, so this script does not print the text. */
#define COMPARE                                                                                    \
	"function main()\n"                                                                        \
	"  print(params.volume, params.rate,\n"                                                    \
	"        params.label == 'Gr\xc3\xbc\xc3\x9f"                                              \
	"e 2', params.heat)\n"                                                                     \
	"end\n"

/* One value that a start does not take */
static void expect_error(const char *text, struct script_param param, const char *error)
{
	run_values(text, &param, 1);
	zassert_equal(report.result, SCRIPT_REFUSED, "%s: %s", error, message);
	zassert_str_equal(message, error, "%s", message);
	zassert_equal(calls, 0);
}

#define CHECKED(_declaration)                                                                      \
	"params = " _declaration "\n"                                                              \
	"function setup() print('setup') end\n"                                                    \
	"function main() print('main') end\n"                                                      \
	"function teardown() print('teardown') end\n"

ZTEST(script, test_params_defaults)
{
	run_values(ALL_TYPES MAIN, NULL, 0);
	zassert_equal(report.result, SCRIPT_DONE, "%s", message);
	zassert_str_equal(output, "5\t0.5\ttest\ttrue\n", "%s", output);
	zassert_str_equal(seen, "heat:b=1 label:t=test rate:n=500/1000 volume:i=5 ", "%s", seen);
	zassert_equal(calls, 1);
}

ZTEST(script, test_params_values)
{
	char name[] = "label";
	char text[] = "Grüße 2";
	struct script_param params[] = {
		script_param_integer("volume", 2),
		script_param_integer("rate", 3),
		script_param_text(name, text),
		script_param_boolean("heat", false),
	};
	static struct script script = {.name = "test"};
	uint32_t first = 0;
	uint32_t second = 0;

	run_values(ALL_TYPES COMPARE, params, ARRAY_SIZE(params));
	zassert_equal(report.result, SCRIPT_DONE, "%s", message);
	/* A number stays a number with a fraction, also from a whole value. */
	zassert_str_equal(output, "2\t3.0\ttrue\tfalse\n", "%s", output);
	zassert_str_equal(seen, "heat:b=0 label:t=Grüße 2 rate:n=3000/1000 volume:i=2 ", "%s",
			  seen);

	/* The engine has its own copy. */
	script.text = "sleep(0.05) " ALL_TYPES COMPARE;
	script.size = strlen(script.text);
	output[0] = '\0';
	zassert_ok(script_start_params(&script, params, ARRAY_SIZE(params), &first));
	memset(name, 'x', sizeof(name) - 1);
	memset(text, 'x', sizeof(text) - 1);
	memset(params, 0, sizeof(params));
	zassert_equal(script_start_params(&script, NULL, 0, &second), -EBUSY);
	wait_for_end();
	zassert_str_equal(output, "2\t3.0\ttrue\tfalse\n", "%s", output);
	zassert_ok(script_start_params(&script, NULL, 0, &second));
	wait_for_end();
	zassert_equal(second, first + 1);

	/* A later start without values has the defaults again. */
	run_values(ALL_TYPES MAIN, NULL, 0);
	zassert_str_equal(output, "5\t0.5\ttest\ttrue\n", "%s", output);
}

/* A text as a user typed it follows the type of the declaration. */
ZTEST(script, test_params_untyped)
{
	const struct script_param params[] = {
		script_param_untyped("volume", "0003"),
		script_param_untyped("rate", "25e-1"),
		script_param_untyped("label", "5"),
		script_param_untyped("heat", "false"),
	};

	run_values(ALL_TYPES "function main()\n"
			     "  print(params.volume + 1, params.rate, type(params.label))\n"
			     "  print(params.heat == false)\n"
			     "end\n",
		   params, ARRAY_SIZE(params));
	zassert_str_equal(output, "4\t2.5\tstring\ntrue\n", "%s %s", output, message);
}

ZTEST(script, test_params_wrong_values)
{
	static const char text[] = CHECKED("{ n = { 2, min = 1, max = 5, whole = true }, "
					   "x = 1.5, s = 'a', b = false }");
	static const struct {
		const char *name;
		const char *value;
		const char *error;
	} cases[] = {
		{"m", "1", "test: parameter m: the script has no such parameter"},
		{"n", "0", "test: parameter n: less than the minimum 1"},
		{"n", "6", "test: parameter n: more than the maximum 5"},
		{"n", "2.0", "test: parameter n: needs a whole number"},
		{"n", "two", "test: parameter n: needs a whole number"},
		{"n", "", "test: parameter n: needs a whole number"},
		{"n", "0x3", "test: parameter n: needs a whole number"},
		{"n", "99999999999999999999", "test: parameter n: the number is too large"},
		{"x", "nan", "test: parameter x: needs a number"},
		{"x", "inf", "test: parameter x: needs a number"},
		{"x", "0x1p4", "test: parameter x: needs a number"},
		{"x", "1e999", "test: parameter x: the number is too large"},
		{"b", "1", "test: parameter b: needs true or false"},
		{"b", "TRUE", "test: parameter b: needs true or false"},
	};

	for (size_t i = 0; i < ARRAY_SIZE(cases); i++) {
		expect_error(text, script_param_untyped(cases[i].name, cases[i].value),
			     cases[i].error);
		/* setup() does not run, and teardown() runs. */
		zassert_str_equal(output, "teardown\n", "%s", output);
	}

	/* A value with a type has this type. */
	expect_error(text, script_param_text("n", "3"), "test: parameter n: needs a whole number");
	expect_error(text, script_param_boolean("x", true), "test: parameter x: needs a number");
	expect_error(text, script_param_integer("s", 1), "test: parameter s: needs a text");
	expect_error(text, script_param_integer("b", 1), "test: parameter b: needs true or false");
	expect_error(text, script_param_number("n", 2.5),
		     "test: parameter n: needs a whole number");
	expect_error(text, script_param_number("x", NAN),
		     "test: parameter x: needs a finite number");
	expect_error(text, script_param_number("x", INFINITY),
		     "test: parameter x: needs a finite number");
	expect_error(text, script_param_number("n", 1e30),
		     "test: parameter n: the number is too large");

	/* A whole number can come as a number with a fraction of zero. */
	{
		struct script_param param = script_param_number("n", 3.0);

		run_values(text, &param, 1);
		zassert_equal(report.result, SCRIPT_DONE, "%s", message);
		zassert_not_null(strstr(seen, "n:i=3 "), "%s", seen);
	}
}

ZTEST(script, test_params_twice)
{
	const struct script_param params[] = {
		script_param_integer("volume", 2),
		script_param_integer("volume", 3),
	};

	run_values(ALL_TYPES MAIN, params, ARRAY_SIZE(params));
	zassert_equal(report.result, SCRIPT_REFUSED, "%s", message);
	zassert_str_equal(message, "test: parameter volume: given twice", "%s", message);
	zassert_str_equal(output, "");
}

/* The limits of the numbers of Lua */
ZTEST(script, test_params_numbers)
{
	static const char text[] = "params = { n = { 1, whole = true }, x = 1.0 }\n"
				   "function main() end\n";
	const struct script_param large = script_param_integer("n", 3000000000LL);
	const struct script_param huge = script_param_number("x", 1e39);

	run_values(text, &large, 1);
	if (IS_ENABLED(CONFIG_LUA_INTEGER_64BIT)) {
		zassert_str_equal(seen, "n:i=3000000000 x:n=1000/1000 ", "%s", seen);
	} else {
		zassert_str_equal(message, "test: parameter n: the number is too large", "%s",
				  message);
	}
	run_values(text, &huge, 1);
	zassert_equal(report.result,
		      IS_ENABLED(CONFIG_LUA_FLOAT_64BIT) ? SCRIPT_DONE : SCRIPT_REFUSED, "%s",
		      message);
}

ZTEST(script, test_params_declaration)
{
	static const struct {
		const char *declaration;
		const char *error;
	} cases[] = {
		{"3", "test: params is not a table"},
		{"{ 'a' }", "test: params: each key must be a name"},
		{"{ ['a b'] = 1 }", "test: params.a b: not a valid name"},
		{"{ ['1a'] = 1 }", "test: params.1a: not a valid name"},
		{"{ ['a\\nb'] = 1 }", "test: params.a?b: not a valid name"},
		{"{ abcdefghijklmnopqrstuvwxyz0123456 = 1 }",
		 "test: params.abcdefghijklmnopqrstuvwxyz012345...: not a valid name"},
		{"{ a = print }", "test: params.a: the default must be a number, a text, true or"
				  " false"},
		{"{ a = {} }", "test: params.a: there is no default"},
		{"{ a = { {} } }", "test: params.a: the default must be a number, a text, true"
				   " or false"},
		{"{ a = { 1, mix = 2 } }", "test: params.a: unknown field mix"},
		{"{ a = { 1, 2 } }", "test: params.a: unknown field 2"},
		{"{ a = { 1, ['x\\ry'] = 2 } }", "test: params.a: unknown field x?y"},
		{"{ a = { 1, [{}] = 2 } }", "test: params.a: a field with a table as name"},
		{"{ a = { 1, [true] = 2 } }", "test: params.a: a field with a boolean as name"},
		{"{ a = 'x\\0y' }", "test: params.a: the default has a zero byte"},
		{"{ a = { 1, unit = 2 } }", "test: params.a: unit must be a text"},
		{"{ a = { 1, help = true } }", "test: params.a: help must be a text"},
		{"{ a = { 1, min = '0' } }", "test: params.a: min must be a number"},
		{"{ a = { 1, max = 0/0 } }", "test: params.a: max must be a number"},
		{"{ a = { 'x', max = 2 } }",
		 "test: params.a: only a number has min, max and whole"},
		{"{ a = { 'x', whole = true } }",
		 "test: params.a: only a number has min, max and whole"},
		{"{ a = { 1, whole = 1 } }", "test: params.a: whole must be true or false"},
		{"{ a = { 1.5, whole = true } }",
		 "test: params.a: the default is not a whole number"},
		{"{ a = { 1, min = 2, max = 1 } }", "test: params.a: min is more than max"},
		{"{ a = { 1, min = 2 } }", "test: params.a: the default is less than min"},
		{"{ a = { 3, max = 2 } }", "test: params.a: the default is more than max"},
		{"{ a = 0/0 }", "test: params.a: the default is not a finite number"},
		{"{ a = 1/0 }", "test: params.a: the default is not a finite number"},
	};

	for (size_t i = 0; i < ARRAY_SIZE(cases); i++) {
		char text[256];

		snprintf(text, sizeof(text),
			 "params = %s\n"
			 "function setup() print('setup') end\n"
			 "function main() end\n",
			 cases[i].declaration);
		run_values(text, NULL, 0);
		zassert_equal(report.result, SCRIPT_FAILED, "%s", cases[i].declaration);
		zassert_str_equal(message, cases[i].error, "%s: %s", cases[i].declaration, message);
		zassert_str_equal(output, "", "%s", output);
	}
}

/*
 * The check of the table runs outside of a coroutine, where nothing can stop a function
 * of the script. So the check must not call one.
 */
ZTEST(script, test_params_no_code)
{
	static const char *const texts[] = {
		/* A key with __tostring */
		"local key = setmetatable({}, { __tostring = function() while true do end; end })\n"
		"params = { a = { 1, [key] = 2 } }\n"
		"function main() end\n",
		/* Texts have a metatable that a script can change. */
		"getmetatable('').__tostring = function() while true do end; end\n"
		"params = { a = { 1, b = 2 } }\n"
		"function main() end\n",
		/* No metamethod of the tables of a declaration */
		"local f = function() while true do end; end\n"
		"local meta = { __index = f, __pairs = f, __len = f, __eq = f, __name = 'n' }\n"
		"params = setmetatable({ a = setmetatable({ 1, max = 0 }, meta) }, meta)\n"
		"function main() end\n",
		"setmetatable(_G, { __index = function() while true do end; end })\n"
		"function main() end\n",
	};

	for (size_t i = 0; i < ARRAY_SIZE(texts); i++) {
		static struct script script = {.name = "test"};

		script.text = texts[i];
		script.size = strlen(texts[i]);
		zassert_ok(script_start_params(&script, NULL, 0, NULL));
		k_sleep(K_MSEC(500));
		if (script_running() != NULL) {
			zassert_ok(script_abort());
			wait_for_end();
			zassert_unreachable("script %zu: the check calls its code", i);
		}
		wait_for_end();
	}
}

/* A default such as 5 takes each number. A whole value arrives as an integer. */
ZTEST(script, test_params_any_number)
{
	static const char text[] = "params = { v = { 5, unit = 'ml' }, f = 5.0,\n"
				   "           c = { 2.0, whole = true } }\n"
				   "function main()\n"
				   "  print(params.v, params.f, params.c)\n"
				   "  for i = 1, params.c do io = i end\n"
				   "  print(io)\n"
				   "end\n";
	static const struct {
		const char *v;
		const char *lines;
	} cases[] = {
		{"2.5", "2.5\t5.0\t2\n2\n"},
		{"3", "3\t5.0\t2\n2\n"},
		{"3.0", "3\t5.0\t2\n2\n"},
		{"-1e1", "-10\t5.0\t2\n2\n"},
	};
	const struct script_param typed[] = {
		script_param_number("v", 3.0),
		script_param_integer("f", 3),
	};
	const struct script_param fraction = script_param_number("v", 2.5);

	run_values(text, NULL, 0);
	zassert_str_equal(output, "5\t5.0\t2\n2\n", "%s %s", output, message);
	zassert_str_equal(seen, "c:i=2 f:n=5000/1000 v:i=5 ", "%s", seen);

	for (size_t i = 0; i < ARRAY_SIZE(cases); i++) {
		const struct script_param param = script_param_untyped("v", cases[i].v);

		run_values(text, &param, 1);
		zassert_str_equal(output, cases[i].lines, "%s: %s %s", cases[i].v, output, message);
	}

	run_values(text, typed, ARRAY_SIZE(typed));
	zassert_str_equal(output, "3\t3.0\t2\n2\n", "%s %s", output, message);
	run_values(text, &fraction, 1);
	zassert_str_equal(seen, "c:i=2 f:n=5000/1000 v:n=2500/1000 ", "%s", seen);
}

/* After a wrong value, teardown() gets the defaults. */
ZTEST(script, test_params_teardown)
{
	static const char text[] = "params = { v = { 5, max = 9 }, c = { 2.0, whole = true },\n"
				   "           s = 'a' }\n"
				   "function main() end\n"
				   "function teardown() print(params.v, params.c, params.s) end\n";
	const struct script_param wrong[] = {
		script_param_integer("v", 10),
		script_param_integer("unknown", 1),
		script_param_number("c", 2.5),
	};

	for (size_t i = 0; i < ARRAY_SIZE(wrong); i++) {
		run_values(text, &wrong[i], 1);
		zassert_equal(report.result, SCRIPT_REFUSED);
		zassert_str_equal(output, "5\t2\ta\n", "%s %s", output, message);
		zassert_equal(calls, 0);
	}

	/* main() did not run, also if teardown() then has an error. */
	run_values("params = {} function main() end function teardown() error('x') end", &wrong[1],
		   1);
	zassert_equal(report.result, SCRIPT_REFUSED, "%s", message);
	zassert_str_equal(script_result_name(report.result), "refused");

	/* An error in the script is no wrong value. */
	run_values("params = { v = 1 } function main() error('x') end", NULL, 0);
	zassert_equal(report.result, SCRIPT_FAILED, "%s", message);

	/* A name in a message has no control characters. */
	{
		const struct script_param control = script_param_integer("a\n\x1b", 1);

		run_values(text, &control, 1);
		zassert_str_equal(message, "test: parameter a??: the script has no such parameter",
				  "%s", message);
	}

	/* A broken declaration stays as it is. */
	run_values("params = { v = { 5 }, w = { 1, max = 0 } }\n"
		   "function main() end\n"
		   "function teardown() print(type(params.v), type(params.w)) end\n",
		   NULL, 0);
	zassert_str_equal(output, "table\ttable\n", "%s %s", output, message);
}

ZTEST(script, test_params_too_many)
{
	static char text[CONFIG_SCRIPT_PARAMS_MAX * 16 + 64];
	char expected[CONFIG_SCRIPT_MESSAGE_SIZE];
	size_t used = snprintf(text, sizeof(text), "params = {");

	for (int i = 0; i <= CONFIG_SCRIPT_PARAMS_MAX; i++) {
		used += snprintf(&text[used], sizeof(text) - used, "p%d=%d,", i, i);
	}
	snprintf(&text[used], sizeof(text) - used, "} function main() end");
	run_values(text, NULL, 0);
	snprintf(expected, sizeof(expected), "test: params has more than %d parameters",
		 CONFIG_SCRIPT_PARAMS_MAX);
	zassert_str_equal(message, expected, "%s", message);
}

ZTEST(script, test_params_without)
{
	/* Without a declaration and without values, nothing changes. */
	run_values("print('a')", NULL, 0);
	zassert_equal(report.result, SCRIPT_DONE, "%s", message);
	zassert_equal(calls, 0);
	run_values("params = {} print('a')", NULL, 0);
	zassert_equal(report.result, SCRIPT_DONE, "%s", message);

	expect_error("function main() print('main') end", script_param_integer("a", 1),
		     "test: parameter a: the script has no such parameter");
	zassert_str_equal(output, "");
	expect_error("print('a')", script_param_integer("a", 1),
		     "test: parameter a: the script has no such parameter");

	run_values("params = { a = 1 } function teardown() print('t') end", NULL, 0);
	zassert_str_equal(message, "test: params needs a function main()", "%s", message);
	zassert_str_equal(output, "t\n", "%s", output);
}

/* setup() and main() can change the values. */
ZTEST(script, test_params_change)
{
	run_values("params = { a = 1 }\n"
		   "local p = params\n"
		   "function setup() params.a = params.a + 1 end\n"
		   "function main() print(p.a) params = nil end\n",
		   NULL, 0);
	zassert_str_equal(output, "2\n", "%s %s", output, message);
}

/* The engine keeps a long text complete, or it does not start. */
ZTEST(script, test_params_start_errors)
{
	static const struct script script = {.name = "test", .text = "x = 1", .size = 5};
	static char text[CONFIG_SCRIPT_PARAMS_SIZE];
	struct script_param params[CONFIG_SCRIPT_PARAMS_MAX + 1];
	struct script_param param;

	memset(text, 'a', sizeof(text) - 1);
	param = script_param_text("s", text);
	zassert_equal(script_start_params(&script, &param, 1, NULL), -ENOSPC);
	/* "s", the text and two zero bytes fill the buffer. */
	text[sizeof(text) - 3] = '\0';
	run_values("params = { s = '' } function main() print(#params.s) end", &param, 1);
	zassert_equal(report.result, SCRIPT_DONE, "%s", message);

	for (size_t i = 0; i < ARRAY_SIZE(params); i++) {
		params[i] = script_param_integer("a", i);
	}
	zassert_equal(script_start_params(&script, params, ARRAY_SIZE(params), NULL), -E2BIG);
	zassert_equal(script_start_params(&script, NULL, 1, NULL), -EINVAL);

	param = script_param_integer("abcdefghijklmnopqrstuvwxyz0123456", 1);
	zassert_equal(script_start_params(&script, &param, 1, NULL), -ENAMETOOLONG);
	param = script_param_integer("", 1);
	zassert_equal(script_start_params(&script, &param, 1, NULL), -EINVAL);
	param = script_param_integer(NULL, 1);
	zassert_equal(script_start_params(&script, &param, 1, NULL), -EINVAL);
	param = script_param_integer("a", 1);
	param.type = (enum script_param_type)99;
	zassert_equal(script_start_params(&script, &param, 1, NULL), -EINVAL);
	param = script_param_text("a", "b");
	param.text = NULL;
	zassert_equal(script_start_params(&script, &param, 1, NULL), -EINVAL);
	zassert_is_null(script_running());
}

/*
 * A full heap ends the run with an error. The table then has all values or all
 * declarations, and never a part of each.
 */
ZTEST(script, test_params_full_heap)
{
	static const char *const names[] = {"a", "b", "c", "d", "e", "f", "g",
					    "h", "i", "j", "k", "l", "m", "n"};
	static const char *const texts[] = {
		"aaaaaaaaaaaaaa", "bbbbbbbbbbbbbb", "cccccccccccccc", "dddddddddddddd",
		"eeeeeeeeeeeeee", "ffffffffffffff", "gggggggggggggg", "hhhhhhhhhhhhhh",
		"iiiiiiiiiiiiii", "jjjjjjjjjjjjjj", "kkkkkkkkkkkkkk", "llllllllllllll",
		"mmmmmmmmmmmmmm", "nnnnnnnnnnnnnn",
	};
	struct script_param params[ARRAY_SIZE(names)];

	for (size_t i = 0; i < ARRAY_SIZE(params); i++) {
		params[i] = script_param_text(names[i], texts[i]);
	}
	run_values("function declare()\n"
		   "  params = { a='', b='', c='', d='', e='', f='', g='', h='', i='', j='',\n"
		   "             k='', l='', m='', n='' }\n"
		   "end\n"
		   "function fill()\n"
		   "  keep = false\n"
		   "  while true do keep = { keep } end\n"
		   "end\n"
		   "function main() end\n"
		   "function teardown() keep = nil print(#params.a == #params.n) end\n"
		   "declare() pcall(fill)\n",
		   params, ARRAY_SIZE(params));
	zassert_equal(report.result, SCRIPT_FAILED, "%s", message);
	zassert_str_equal(message, "test: not enough memory", "%s", message);
	zassert_str_equal(output, "true\n", "%s", output);
}
