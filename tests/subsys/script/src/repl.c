/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The prompt */

#include <errno.h>
#include <string.h>

#include "common.h"

#define CTRL_C "\x03"
#define CTRL_D "\x04"
#define CTRL_H "\x08"
#define CTRL_U "\x15"
#define DELETE "\x7f"
#define UP     "\x1b[A"
#define DOWN   "\x1b[B"

/* What the engine wrote to the console. If the text is too long, only the end. */
static char console[512];
static size_t console_size;
static K_SEM_DEFINE(prompt_sem, 0, K_SEM_MAX_LIMIT);

static void write_console(const char *text)
{
	size_t length = strlen(text);

	if (console_size + length >= sizeof(console)) {
		console_size = 0;
	}
	if (length < sizeof(console)) {
		strcpy(&console[console_size], text);
		console_size += length;
	}
	if (strcmp(text, "lua> ") == 0) {
		k_sem_give(&prompt_sem);
	}
}

static void clear(void)
{
	k_sem_reset(&prompt_sem);
	console_size = 0;
	console[0] = '\0';
	output[0] = '\0';
}

static void put(const char *text)
{
	/* The engine needs time to empty the queue. */
	for (size_t left = strlen(text); left > 0;) {
		size_t size = MIN(left, 256);

		script_repl_input((const uint8_t *)text, size);
		text += size;
		left -= size;
		k_msleep(20);
	}
}

static void wait_for_prompt(void)
{
	zassert_ok(k_sem_take(&prompt_sem, K_SECONDS(5)), "no prompt: %s", output);
}

static void open_repl(const struct script *script)
{
	clear();
	message[0] = '\0';
	zassert_ok(script_repl_start(script, write_console));
	wait_for_prompt();
}

static void leave(void)
{
	put(CTRL_D);
	wait_for_end();
	zassert_equal(report.result, SCRIPT_DONE, "%s", message);
}

/* Type a complete input and compare what it prints. */
static void check(const char *text, const char *lines)
{
	clear();
	put(text);
	wait_for_prompt();
	zassert_str_equal(output, lines, "%s: %s", text, output);
}

/* Type text that Lua cannot load. The prompt then waits for Ctrl+C. */
static void check_lock(const char *text, const char *lines)
{
	clear();
	put(text);
	k_msleep(20);
	zassert_str_equal(output, lines, "%s: %s", text, output);
	zassert_not_null(strstr(console, "ignores all input until you press Ctrl+C\n"), "%s",
			 console);
	put("print('bad')\r" CTRL_D);
	zassert_equal(k_sem_take(&prompt_sem, K_NO_WAIT), -EBUSY, "%s", console);
	zassert_str_equal(output, lines, "%s: %s", text, output);
	put(CTRL_C);
	wait_for_prompt();
}

ZTEST(script, test_repl)
{
	open_repl(NULL);
	check("6 * 7\r", "42\n");
	check("x = 5\r", "");
	check("x, nil, 'a'\r", "5\tnil\ta\n");
	check("local y = 1\r", "");
	check("y\r", "nil\n");
	check("\r", "");
	check("-- a comment\r", "");
	check("return x + 1\n", "6\n");
	check("function f(a)\r\n  return a + x\r\n\r\nend\r\n", "");
	check("f(\r1)\r", "6\n");
	check("sleep(0.01) print('a') return 1\r", "a\n1\n");
	check("parallel(function() print('b') end, function() print('c') end)\r", "b\nc\n");

	/* The error does not end the prompt. */
	check("f({})\r", "input:2: attempt to perform arithmetic on a table value (local 'a')\n");
	check_lock("x = = 1\r", "input:1: unexpected symbol near '='\n");
	check("error({})\r", "the error is not a text\n");
	check("spawn(sleep):join()\r",
	      "bad argument #1 to 'sleep' (number expected, got no value)\n");
	check("coroutine_yield()\r",
	      "input:1: attempt to call a nil value (global 'coroutine_yield')\n");
	check("coroutine\r", "nil\n");
	check("x\r", "5\n");
	leave();
	/* Only print() counts, not the results that the prompt shows. */
	zassert_str_equal(prints, "a\nb\nc\n");
	zassert_str_equal(report.script->name, "repl");
	zassert_is_null(report.script->text);
	zassert_true(report.prompt);

	/* The next prompt has no old variables. */
	open_repl(NULL);
	check("x\r", "nil\n");
	leave();
	expect("print(x)", SCRIPT_DONE, "nil\n", "");
	zassert_false(report.prompt);

	/* The report is also right if the prompt ends before it opens. */
	zassert_ok(script_repl_start(NULL, write_console));
	zassert_ok(script_abort());
	wait_for_end();
	zassert_equal(report.result, SCRIPT_ABORTED);
	zassert_true(report.prompt);
}

ZTEST(script, test_repl_keys)
{
	open_repl(NULL);
	check("6 * 8" DELETE "9" CTRL_H "7\r", "42\n");
	check("wrong" CTRL_U "1\r", "1\n");
	/* Two characters with more than one byte */
	check("#'\xc3\xa4\xe2\x82\xac" DELETE DELETE "'\r", "0\n");
	check("#'\t'\r", "1\n");
	/* The cursor keys select old lines. Other keys have no effect. */
	check(UP UP UP "\x1b[C\x1b[3~\x1bOP\r", "1\n");
	check("'new'" UP UP DOWN "\r", "1\n");
	check(UP DOWN "2\r", "2\n");
	for (int i = 0; i < 100; i++) {
		put(UP);
	}
	check(CTRL_U "3\r", "3\n");
	/* Bytes that are no text */
	check("\xff\x01\x80" DELETE DELETE DELETE DELETE "4\r", "4\n");

	/* ESC alone and an incomplete sequence do not change the next key. */
	check("\x1b'k'\r", "k\n");
	check("6\x1b\r", "6\n");
	check("7\x1b[\r", "7\n");
	check("8\x1b[1;" DELETE "9\r", "9\n");

	/* Ctrl+D leaves only with an empty line. */
	check("1 +" CTRL_D " 1\r", "2\n");
	clear();
	put("function f()\r");
	leave();
	zassert_str_equal(output, "");
}

/* Too much input must not run in parts. */
ZTEST(script, test_repl_long_input)
{
	static char text[CONFIG_SCRIPT_REPL_INPUT_SIZE + 2];

	open_repl(NULL);
	memset(text, ' ', sizeof(text) - 1);
	text[0] = '1';
	text[CONFIG_SCRIPT_REPL_INPUT_SIZE - 3] = '\r';
	text[CONFIG_SCRIPT_REPL_INPUT_SIZE - 2] = '\0';
	check(text, "1\n");

	/* The rest of a paste does not run either. */
	memset(text, ' ', sizeof(text) - 1);
	clear();
	put(text);
	put("print('bad')\rprint('bad')\r");
	put(CTRL_C);
	wait_for_prompt();
	zassert_not_null(strstr(console, "the input is too long"), "%s", console);
	check("2\r", "2\n");

	clear();
	put("event.block(100)\r");
	for (int i = 0; i <= CONFIG_SCRIPT_REPL_QUEUE_SIZE / 9; i++) {
		script_repl_input((const uint8_t *)"print(1)\r", 9);
	}
	wait_for_prompt();
	k_msleep(20);
	zassert_not_null(strstr(console, "the input is too fast"), "%s", console);
	put(CTRL_C);
	wait_for_prompt();
	zassert_str_equal(output, "");

	/* After an error, the rest does not run. */
	check("error('a')\rprint('bad')\r", "input:1: a\n");
	check("3\r", "3\n");
	leave();
}

ZTEST(script, test_repl_cancel)
{
	static const char *const inputs[] = {
		"while true do end\r",
		"while true do pcall(error) end\r",
		"sleep(1000)\r",
		"parallel(function() sleep(1000) end, function() while true do end; end)\r",
		"spawn(function() sleep(1000) end) wait_until(function() end)\r",
		"local x <close> = setmetatable({}, {__close = function() while true do end; end}) "
		"sleep(1000)\r",
		"t = {} while true do pcall(function() while true do t = {t} end; end) end\r",
		"for i = 1, 1000 do print(1) end while true do print(1) end\r",
		"function f()\r",
		"half",
	};
	struct script_heap before;
	struct script_heap after;

	open_repl(NULL);
	check("x = 5 t = nil\r", "");
	for (int round = 0; round < 3; round++) {
		ARRAY_FOR_EACH(inputs, i) {
			clear();
			put(inputs[i]);
			k_msleep(30);
			/* Without a garbage collection, a full heap can end the input. */
			zassert_true(k_sem_take(&prompt_sem, K_NO_WAIT) == -EBUSY ||
					     IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF),
				     "%s", inputs[i]);
			script_repl_input((const uint8_t *)CTRL_C, 1);
			wait_for_prompt();
			zassert_not_null(strstr(console, "^C\n"), "%s: %s", inputs[i], console);
			check("t = nil\r", "");
			check("x\r", "5\n");
		}
		script_heap_get(round == 0 ? &before : &after);
	}
	/* The coroutines of the inputs that ended do not stay in the heap. */
	zassert_within(after.used, before.used, 100, "%zu %zu", before.used, after.used);

	/* Ctrl+C with nothing to end */
	script_repl_input((const uint8_t *)CTRL_C CTRL_C, 2);
	wait_for_prompt();
	check("x\r", "5\n");
	leave();
}

/* The rest of a function must not run alone, at any speed of a paste. */
ZTEST(script, test_repl_error_in_function)
{
	static const char *const lines[] = {
		"function f()\r", "x = = 1\r", "print('bad')\r", "\r", "print('bad')\r", "end\r",
	};
	static const int delays[] = {10, 60, 500};

	open_repl(NULL);
	ARRAY_FOR_EACH(delays, i) {
		/* The error is in the second line, then in the first one. */
		for (size_t first = 0; first < 2; first++) {
			clear();
			for (size_t line = first; line < ARRAY_SIZE(lines); line++) {
				script_repl_input((const uint8_t *)lines[line],
						  strlen(lines[line]));
				k_msleep(delays[i]);
			}
			zassert_str_equal(output,
					  first == 0 ? "input:2: unexpected symbol near '='\n"
						     : "input:1: unexpected symbol near '='\n",
					  "%d ms: %s", delays[i], output);
			zassert_equal(k_sem_take(&prompt_sem, K_NO_WAIT), -EBUSY);
			put(CTRL_C);
			wait_for_prompt();
			check("f\r", "nil\n");
		}
	}

	/* script_stop() also ends a prompt that waits for Ctrl+C. */
	put("x = = 1\r");
	zassert_ok(script_stop());
	wait_for_end();
	zassert_equal(report.result, SCRIPT_STOPPED);
}

/* The prompt also ends if bytes arrive all the time. */
ZTEST(script, test_repl_end_during_input)
{
	static int (*const requests[])(void) = {script_stop, script_abort};

	ARRAY_FOR_EACH(requests, i) {
		open_repl(NULL);
		put("while true do end\r" CTRL_C);
		for (int byte = 0; byte < 20; byte++) {
			if (byte == 10) {
				zassert_ok(requests[i]());
			}
			script_repl_input((const uint8_t *)"a", 1);
			k_msleep(20);
		}
		zassert_is_null(script_running());
		wait_for_end();
		zassert_equal(report.result, i == 0 ? SCRIPT_STOPPED : SCRIPT_ABORTED);
	}
}

/* The user can free the memory with an input. */
ZTEST(script, test_repl_full_heap)
{
	open_repl(NULL);
	for (int i = 0; i < 5; i++) {
		check("t = {} while true do t[#t + 1] = {} end\r", "not enough memory\n");
		check("while true do t = {t} end\r", "not enough memory\n");
		check("while true do t[#t + 1] = 1 end\r", "not enough memory\n");
		check("t = nil\r", "");
		check("s = ('a'):rep(1000) return #s\r", "1000\n");
	}
	/* Free and use the memory in the same input. */
	check("t = {} while true do t[#t + 1] = {} end\r", "not enough memory\n");
	check("t = nil return ('a'):rep(3)\r", "aaa\n");
	leave();
}

/* All scripts that try to prevent their end, as an input */
ZTEST(script, test_repl_endless)
{
	STRUCT_SECTION_FOREACH(script, script) {
		int64_t begin;
		int duration;

		if (strncmp(script->name, "endless_", strlen("endless_")) != 0) {
			continue;
		}
		open_repl(NULL);
		clear();
		put("do ");
		for (size_t i = 0; i < script->size; i++) {
			script_repl_input((const uint8_t *)&script->text[i], 1);
			if (i % 256 == 255) {
				k_msleep(20);
			}
		}
		put("\nend\n");
		zassert_true(WAIT_FOR(output[0] != '\0', 5000000, k_msleep(1)), "%s: %s",
			     script->name, console);
		k_msleep(100);
		clear();
		begin = k_uptime_get();
		script_repl_input((const uint8_t *)CTRL_C, 1);
		wait_for_prompt();
		/* This includes the time for the rest of a paste. */
		duration = (int)(k_uptime_get() - begin);
		TC_PRINT("%s: prompt after %d ms\n", script->name, duration);
		zassert_true(duration < 300, "%s: %d ms", script->name, duration);
		check("6 * 7\r", "42\n");
		zassert_ok(script_abort());
		wait_for_end();
	}
}

ZTEST(script, test_repl_with_script)
{
	static const char text[] = "local n = 0\n"
				   "function setup() print('setup') end\n"
				   "function main() n = n + 1 print('main', n) end\n"
				   "function teardown() print('teardown') end";
	static const struct script script = {
		.name = "test", .text = text, .size = sizeof(text) - 1};
	static const char endless[] = "x = 7 while true do end function main() end";
	static const struct script endless_script = {
		.name = "test", .text = endless, .size = sizeof(endless) - 1};
	static const char plain[] = "print('bad')";
	static const struct script plain_script = {
		.name = "test", .text = plain, .size = sizeof(plain) - 1};

	/* Loading does not call the functions, and leaving does not call teardown(). */
	open_repl(&script);
	zassert_str_equal(output, "");
	check("setup()\r", "setup\n");
	check("main() main()\r", "main\t1\nmain\t2\n");
	check("teardown()\r", "teardown\n");
	clear();
	leave();
	zassert_str_equal(output, "");
	zassert_equal(report.script, &script);
	zassert_true(report.prompt);

	/* The prompt is the one script that runs. script_stop() calls teardown(). */
	open_repl(&script);
	zassert_equal(script_running(), &script);
	zassert_equal(script_start(&script), -EBUSY);
	zassert_equal(script_repl_start(NULL, write_console), -EBUSY);
	check("n = 1\r", "");
	zassert_ok(script_stop());
	wait_for_end();
	zassert_equal(report.result, SCRIPT_STOPPED);
	zassert_str_equal(output, "teardown\n");

	open_repl(&script);
	put("while true do end\r");
	zassert_ok(script_stop());
	wait_for_end();
	zassert_equal(report.result, SCRIPT_STOPPED);
	zassert_str_equal(output, "teardown\n");

	open_repl(&script);
	put("while true do end\r");
	zassert_ok(script_abort());
	wait_for_end();
	zassert_equal(report.result, SCRIPT_ABORTED);
	zassert_str_equal(output, "");

	/* A script without main() would run now, so the engine does not load it. */
	clear();
	zassert_ok(script_repl_start(&plain_script, write_console));
	wait_for_end();
	zassert_equal(report.result, SCRIPT_FAILED);
	zassert_str_equal(message, "test: the prompt needs a function main()");
	zassert_str_equal(output, "");

	/* Ctrl+C also ends the lines outside of all functions. */
	clear();
	zassert_ok(script_repl_start(&endless_script, write_console));
	k_msleep(100);
	script_repl_input((const uint8_t *)CTRL_C, 1);
	wait_for_prompt();
	check("x\r", "7\n");
	leave();

	zassert_equal(script_repl_start(NULL, NULL), -EINVAL);
	zassert_equal(script_repl_start(&(struct script){0}, write_console), -EINVAL);
	script_repl_input((const uint8_t *)"x\r", 2);
}

#ifdef CONFIG_SCRIPT_STATUS
#ifdef CONFIG_SCRIPT_PARAMS
/* The prompt loads a script with the defaults of its parameters. */
ZTEST(script, test_repl_params)
{
	static const char text[] = "params = { n = { 4, max = 5 } }\nfunction main() end";
	static const struct script script = {
		.name = "test",
		.text = text,
		.size = sizeof(text) - 1,
	};

	open_repl(&script);
	check("params.n + 1\r", "5\n");
	leave();
}
#endif

ZTEST(script, test_repl_status)
{
	struct script_status status;
	struct script_strand strand;

	open_repl(NULL);
	zassert_ok(script_status_get(&status, &strand, 1));
	zassert_str_equal(status.name, "repl");
	zassert_str_equal(script_phase_name(status.phase), "prompt");
	zassert_equal(status.strand_count, 0);

	check("n = 0\r", "");
	put("while true do\rn = n + 1 end\r");
	k_msleep(50);
	zassert_ok(script_status_get(&status, &strand, 1));
	zassert_equal(status.strand_count, 1);
	zassert_equal(strand.line, 2);
	zassert_ok(script_abort());
	wait_for_end();
}
#endif
