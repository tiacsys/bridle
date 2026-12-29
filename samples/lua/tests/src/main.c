/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/util.h>

#include "run.h"

/* The value for a 64-bit target is larger, because pointers are larger. */
#define NEED(on_32bit, on_64bit) (IS_ENABLED(CONFIG_64BIT) ? (on_64bit) : (on_32bit))

/*
 * The smallest heap in KB with which a test has its usual result, with a margin.
 * The values are measured on mps2/an385 and native_sim. A new test file that is
 * not in the table always runs.
 *
 * Some files leave out all their content here. The sample does not run them:
 * TEST_BUILD marks a file that needs the test build of Lua, and SETTINGS a file
 * that returns at once because of _soft or _port.
 */
#define TEST_BUILD SIZE_MAX
#define SETTINGS   (SIZE_MAX - 1)

static const struct {
	const char *name;
	size_t heap_kb;
} needs[] = {
	{"api", TEST_BUILD},
	{"attrib", NEED(70, 90)},
	{"big", SETTINGS},
	{"bitwise", NEED(52, 68)},
	{"bwcoercion", NEED(32, 40)},
	{"calls", NEED(420, 580)},
	{"closure", NEED(104, 180)},
	{"code", TEST_BUILD},
	{"constructs", NEED(640, 840)},
	{"coroutine", NEED(70000, 113000)},
	{"cstack", NEED(32500, 61000)},
	{"db", NEED(135, 165)},
	{"errors", NEED(82, 116)},
	{"events", NEED(76, 100)},
	{"files", NEED(128, 164)},
	{"gc", NEED(13800, 13800)},
	{"gengc", NEED(36, 48)},
	{"goto", NEED(170, 250)},
	{"heavy", NEED(36, 48)},
	{"literals", NEED(360, 376)},
	{"locals", NEED(44000, 74000)},
	{"main", SETTINGS},
	{"math", NEED(116, 150)},
	{"memerr", TEST_BUILD},
	{"nextvar", NEED(970, 1340)},
	{"pm", NEED(195, 250)},
	{"sort", NEED(190, 350)},
	{"strings", NEED(82, 124)},
	{"tpack", NEED(112, 150)},
	{"tracegc", NEED(24, 32)},
	{"utf8", NEED(46, 62)},
	{"vararg", NEED(232, 425)},
	{"verybig", NEED(32, 44)},
};

#define HEAP_KB (CONFIG_SAMPLE_LUA_TESTS_HEAP_SIZE / 1024)

static K_THREAD_STACK_DEFINE(test_stack, CONFIG_SAMPLE_LUA_TESTS_STACK_SIZE);
static struct k_thread test_thread;

static const struct test_file *current;
static struct test_result result;

enum outcome {
	PASSED,
	FAILED,
	SKIPPED,
};

static size_t need_kb(const char *name)
{
	ARRAY_FOR_EACH_PTR(needs, need) {
		if (strcmp(need->name, name) == 0) {
			return need->heap_kb;
		}
	}

	return 0;
}

static void test_entry(void *quiet, void *p2, void *p3)
{
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	test_run(current, quiet != NULL, &result);
}

/* Tell why the sample does not run a test. Return false if it runs. */
static bool print_skip(const struct shell *sh, const char *name)
{
	size_t kb = need_kb(name);

	if (kb == TEST_BUILD) {
		shell_print(sh, "%s: SKIP, needs the test build of Lua", name);
	} else if (kb == SETTINGS) {
		shell_print(sh, "%s: SKIP, leaves out all with _soft and _port", name);
	} else if (kb > HEAP_KB) {
		shell_print(sh, "%s: SKIP, needs %zu KB, the heap has %d KB", name, kb, HEAP_KB);
	} else {
		return false;
	}

	return true;
}

/* Run one test on its own thread and print the result. */
static enum outcome run_one(const struct shell *sh, const struct test_file *test, bool quiet)
{
	if (print_skip(sh, test->name)) {
		return SKIPPED;
	}

	current = test;
	k_thread_create(&test_thread, test_stack, K_THREAD_STACK_SIZEOF(test_stack), test_entry,
			quiet ? (void *)1 : NULL, NULL, NULL, K_LOWEST_APPLICATION_THREAD_PRIO, 0,
			K_NO_WAIT);
	k_thread_join(&test_thread, K_FOREVER);

	if (result.passed) {
		shell_print(sh, "%s: PASS, heap peak %zu KB", test->name,
			    DIV_ROUND_UP(result.peak, 1024));
		return PASSED;
	}

	/* The table of memory needs can be wrong, for example after an update. */
	if (strstr(result.message, "not enough memory") != NULL) {
		shell_print(sh,
			    "%s: SKIP, not enough memory, the heap has %d KB, see "
			    "CONFIG_SAMPLE_LUA_TESTS_HEAP_SIZE",
			    test->name, HEAP_KB);
		return SKIPPED;
	}

	shell_print(sh, "%s: FAIL, heap peak %zu KB: %s", test->name,
		    DIV_ROUND_UP(result.peak, 1024), result.message);
	return FAILED;
}

static int cmd_list(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	for (size_t i = 0; i < test_count(); i++) {
		const char *name = test_get(i)->name;
		size_t kb = need_kb(name);

		if (kb == TEST_BUILD) {
			shell_print(sh, "%s (skipped, needs the test build of Lua)", name);
		} else if (kb == SETTINGS) {
			shell_print(sh, "%s (skipped, leaves out all with _soft and _port)", name);
		} else if (kb > HEAP_KB) {
			shell_print(sh, "%s (skipped, needs %zu KB)", name, kb);
		} else {
			shell_print(sh, "%s", name);
		}
	}

	return 0;
}

static int cmd_run(const struct shell *sh, size_t argc, char **argv)
{
	size_t counts[3] = {0};

	ARG_UNUSED(argc);

	if (strcmp(argv[1], "all") == 0) {
		for (size_t i = 0; i < test_count(); i++) {
			counts[run_one(sh, test_get(i), true)]++;
		}
		shell_print(sh, "%zu tests: %zu passed, %zu failed, %zu skipped", test_count(),
			    counts[PASSED], counts[FAILED], counts[SKIPPED]);

		return (counts[FAILED] == 0) ? 0 : -ENOEXEC;
	}

	for (size_t i = 0; i < test_count(); i++) {
		if (strcmp(argv[1], test_get(i)->name) == 0) {
			return (run_one(sh, test_get(i), false) == FAILED) ? -ENOEXEC : 0;
		}
	}

	shell_error(sh, "no test '%s', see 'lua_test list'", argv[1]);

	return -ENOENT;
}

/* clang-format off */
SHELL_STATIC_SUBCMD_SET_CREATE(sub_lua_test,
	SHELL_CMD_ARG(list, NULL, "List the tests", cmd_list, 1, 0),
	SHELL_CMD_ARG(run, NULL, "Run one test: run <name>|all", cmd_run, 2, 0),
	SHELL_SUBCMD_SET_END
);

SHELL_CMD_REGISTER(lua_test, &sub_lua_test, "Lua's own tests", NULL);
/* clang-format on */
