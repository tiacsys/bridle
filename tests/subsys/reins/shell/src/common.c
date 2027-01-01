/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/shell/shell_dummy.h>
#include <zephyr/ztest.h>

#include "common.h"

/**
 * @defgroup bridle_reins_shell_tests Reins Shell Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

#define PREFIX "@reins "

static char answer[CONFIG_SHELL_BACKEND_DUMMY_BUF_SIZE];

const char *run(const char *command, int expected)
{
	const struct shell *sh = shell_backend_dummy_get_ptr();
	const char *output;
	const char *start;
	size_t size;
	int ret;

	shell_backend_dummy_clear_output(sh);
	ret = shell_execute_cmd(sh, command);
	output = shell_backend_dummy_get_output(sh, &size);
	zassert_equal(ret, expected, "%s returns %d: %s", command, ret, output);

	start = strstr(output, PREFIX);
	zassert_not_null(start, "%s: no answer in \"%s\"", command, output);
	zassert_is_null(strstr(start + 1, PREFIX), "%s: two answers in \"%s\"", command, output);
	zassert_true(size < sizeof(answer), "%s: the answer is too long", command);
	strcpy(answer, start + strlen(PREFIX));
	zassert_equal_ptr(strchr(answer, '\n'), strrchr(answer, '\n'), "%s: more than one line: %s",
			  command, answer);

	return answer;
}

void expect(const char *text)
{
	zassert_not_null(strstr(answer, text), "No %s in %s", text, answer);
}

void expect_not(const char *text)
{
	zassert_is_null(strstr(answer, text), "%s in %s", text, answer);
}

void *wait_for_shell(void)
{
	const struct shell *sh = shell_backend_dummy_get_ptr();

	zassert_true(WAIT_FOR(shell_ready(sh), USEC_PER_SEC, k_msleep(1)));

	return NULL;
}
