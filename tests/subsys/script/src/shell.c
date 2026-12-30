/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <string.h>

#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_dummy.h>

#include "common.h"

static const char *execute(const char *command, int rc)
{
	const struct shell *sh = shell_backend_dummy_get_ptr();
	size_t size;

	WAIT_FOR(shell_ready(sh), 1000000, k_msleep(1));
	shell_backend_dummy_clear_output(sh);
	zassert_equal(shell_execute_cmd(sh, command), rc, "%s", command);

	return shell_backend_dummy_get_output(sh, &size);
}

static const char *result(void)
{
	size_t size;

	wait_for_end();

	return shell_backend_dummy_get_output(shell_backend_dummy_get_ptr(), &size);
}

#define ZASSERT_CONTAINS(text, part)                                                               \
	do {                                                                                       \
		const char *const t = text;                                                        \
                                                                                                   \
		zassert_not_null(strstr(t, part), "%s", t);                                        \
	} while (false)

ZTEST(script, test_shell_start)
{
	const char *text;

	execute("script start heat", 0);
	text = result();
	ZASSERT_CONTAINS(text, "[heat] power\t100");
	ZASSERT_CONTAINS(text, "script heat: done after ");

	ZASSERT_CONTAINS(execute("script start nothing", -ENOENT), "there is no script nothing");
}

ZTEST(script, test_shell_stop)
{
	const char *text;

	execute("script start endless_pcall", 0);
	k_msleep(50);
	ZASSERT_CONTAINS(execute("script list", 0), "endless_pcall (running)");
	ZASSERT_CONTAINS(execute("script start heat", -EBUSY), "another script runs");
	execute("script stop", 0);
	text = result();
	ZASSERT_CONTAINS(text, "[endless_pcall] teardown");
	ZASSERT_CONTAINS(text, "script endless_pcall: stopped");

	ZASSERT_CONTAINS(execute("script stop", -ESRCH), "no script runs");
}

ZTEST(script, test_shell_status)
{
	const char *text;

	execute("script start waiting", 0);
	k_msleep(100);
	text = execute("script status", 0);
	ZASSERT_CONTAINS(text, "script waiting: main\r\n");
	ZASSERT_CONTAINS(text, "  line 7: waits in parallel\r\n");
	ZASSERT_CONTAINS(text, "  line 10: waits in sleep\r\n");
	ZASSERT_CONTAINS(text, "  line 14: calculates\r\n");
	ZASSERT_CONTAINS(text, "  C function: waits in start\r\n");
	ZASSERT_CONTAINS(text, "garbage collection: ");
	ZASSERT_CONTAINS(text, " bytes used, ");
	execute("script abort", 0);
	result();

	ZASSERT_CONTAINS(execute("script status", 0), "no script runs");
}

ZTEST(script, test_shell_trace)
{
	const char *text;

	execute("script trace on", 0);
	execute("script start heat", 0);
	text = result();
	ZASSERT_CONTAINS(text, "[heat] trace: line ");

	execute("script trace off", 0);
	execute("script start heat", 0);
	text = result();
	zassert_is_null(strstr(text, "trace"), "%s", text);

	ZASSERT_CONTAINS(execute("script trace maybe", -EINVAL), "use on or off");
}

ZTEST(script, test_shell_abort)
{
	const char *text;

	execute("script start endless_pcall", 0);
	k_msleep(50);
	execute("script abort", 0);
	text = result();
	zassert_is_null(strstr(text, "teardown"), "%s", text);
	ZASSERT_CONTAINS(text, "script endless_pcall: aborted");

	ZASSERT_CONTAINS(execute("script abort", -ESRCH), "no script runs");
}

/* The output needs stack too, also at the end of a long chain of calls. */
ZTEST(script, test_shell_deep_output)
{
	execute("script start deep_pcall", 0);
	result();
	zassert_equal(report.result, SCRIPT_FAILED);
	zassert_str_equal(message, "deep_pcall:15: end");

	execute("script start deep_gsub", 0);
	result();
	zassert_equal(report.result, SCRIPT_DONE, "%s", message);
}

/* A shell shows only the scripts that a shell started. */
ZTEST(script, test_shell_other_scripts)
{
	size_t size;
	const char *text;

	execute("script start heat", 0);
	result();
	shell_backend_dummy_clear_output(shell_backend_dummy_get_ptr());
	expect("print('a') error('b')", SCRIPT_FAILED, "a\n", "test:1: b");
	text = shell_backend_dummy_get_output(shell_backend_dummy_get_ptr(), &size);
	zassert_equal(size, 0, "%s", text);

	/* A shell cannot take the output of a script that runs. */
	start("sleep(0.05) print('a')");
	ZASSERT_CONTAINS(execute("script start heat", -EBUSY), "another script runs");
	shell_backend_dummy_clear_output(shell_backend_dummy_get_ptr());
	text = result();
	zassert_is_null(strstr(text, "test"), "%s", text);
}

static bool hold_report;
static K_SEM_DEFINE(held_sem, 0, 1);
static K_SEM_DEFINE(release_sem, 0, 1);

static void hold(const struct script_report *r)
{
	ARG_UNUSED(r);

	if (hold_report) {
		hold_report = false;
		k_sem_give(&held_sem);
		k_sem_take(&release_sem, K_SECONDS(5));
	}
}

/* The name decides the order: this listener comes before the one of the shell. */
SCRIPT_LISTENER_DEFINE(a_slow_listener, NULL, hold);

/* Run a command while the report of the last script is not complete. */
static void execute_before_report(const char *command)
{
	zassert_ok(k_sem_take(&held_sem, K_SECONDS(5)));
	execute(command, 0);
	k_sem_give(&release_sem);
}

/* Wait for a report in the shell. It must be the only one. */
static const char *only_report(const char *text)
{
	const struct shell *sh = shell_backend_dummy_get_ptr();
	static char copy[CONFIG_SHELL_BACKEND_DUMMY_BUF_SIZE];
	const char *first;
	size_t size;

	k_msleep(200);
	zassert_is_null(script_running());
	strncpy(copy, shell_backend_dummy_get_output(sh, &size), sizeof(copy) - 1);
	first = strstr(copy, text);
	zassert_not_null(first, "%s", copy);
	zassert_is_null(strstr(first + 1, text), "%s", copy);

	return copy;
}

ZTEST(script, test_shell_start_before_report)
{
	hold_report = true;
	zassert_ok(script_start(script_find("heat")));
	execute_before_report("script start heat");
	ZASSERT_CONTAINS(only_report("script heat: done"), "[heat] power\t100");
}

#ifdef CONFIG_SCRIPT_REPL
static void ignore(const char *text)
{
	ARG_UNUSED(text);
}

ZTEST(script, test_shell_prompt_before_report)
{
	hold_report = true;
	zassert_ok(script_repl_start(NULL, ignore));
	script_repl_input((const uint8_t *)"\x04", 1);
	execute_before_report("script repl");
	k_msleep(100);
	script_repl_input((const uint8_t *)"6 * 7\r\x04", 7);
	ZASSERT_CONTAINS(only_report("script repl: done"), "lua> 6 * 7");
}
#endif

#ifdef CONFIG_SCRIPT_PARAMS
ZTEST(script, test_shell_params)
{
	const char *text;
	char many[CONFIG_SHELL_CMD_BUFF_SIZE];
	size_t used;

	execute("script start dose", 0);
	ZASSERT_CONTAINS(result(), "[dose] 5\ttest");

	execute("script start dose volume=3 label=\"test 2\"", 0);
	ZASSERT_CONTAINS(result(), "[dose] 3\ttest 2");

	execute("script start dose label='say \"a=b\"' volume=\"2\"", 0);
	ZASSERT_CONTAINS(result(), "[dose] 2\tsay \"a=b\"");

	execute("script start dose label=", 0);
	ZASSERT_CONTAINS(result(), "[dose] 5\t\r\n");

	/* The shell treats these characters as wildcards in the names of commands. */
	execute("script start dose label=a*?", 0);
	ZASSERT_CONTAINS(result(), "[dose] 5\ta*?");

	execute("script start dose volume=2.5", 0);
	ZASSERT_CONTAINS(result(), "[dose] 2.5\ttest");

	execute("script start dose volume=7", 0);
	text = result();
	ZASSERT_CONTAINS(text, "dose: parameter volume: more than the maximum 5");
	ZASSERT_CONTAINS(text, "script dose: refused");

	ZASSERT_CONTAINS(execute("script start dose volume", -EINVAL),
			 "use name=value, not volume");
	ZASSERT_CONTAINS(execute("script start dose =3", -EINVAL), "use name=value, not =3");
	ZASSERT_CONTAINS(
		execute("script start dose abcdefghijklmnopqrstuvwxyz0123456=1", -ENAMETOOLONG),
		"a name is longer than 32 bytes");

	used = snprintk(many, sizeof(many), "script start dose");
	for (int i = 0; i <= CONFIG_SCRIPT_PARAMS_MAX; i++) {
		used += snprintk(&many[used], sizeof(many) - used, " a=1");
	}
	/* The shell has its own limit of words. */
	zassert_not_equal(shell_execute_cmd(shell_backend_dummy_get_ptr(), many), 0);
	zassert_is_null(script_running());

	/* The next start works. */
	execute("script start dose volume=1", 0);
	ZASSERT_CONTAINS(result(), "[dose] 1\ttest");
}
#endif
