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
	execute("script start heat", 0);
	result();
	expect("local n = 0\n"
	       "local function f() n = n + 1 if n % 5 == 0 then print(1) end return pcall(f) end\n"
	       "f() error('end')",
	       SCRIPT_FAILED, output, "test:3: end");
	expect("local function f() print(1.5) local s = ('x'):gsub('x', f) end pcall(f)",
	       SCRIPT_DONE, output, "");
}
