/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include "common.h"

char output[256];
struct script_report report;
char message[CONFIG_SCRIPT_MESSAGE_SIZE];
int64_t report_time;

static K_SEM_DEFINE(end_sem, 0, K_SEM_MAX_LIMIT);

static void save_output(const struct script *script, const char *line)
{
	size_t used = strlen(output);

	ARG_UNUSED(script);
	snprintk(&output[used], sizeof(output) - used, "%s\n", line);
}

static void save_report(const struct script_report *r)
{
	report_time = k_uptime_get();
	report = *r;
	strcpy(message, r->message);
	k_sem_give(&end_sem);
}

SCRIPT_LISTENER_DEFINE(test_listener, save_output, save_report);

void start(const char *text)
{
	static struct script script = {.name = "test"};

	script.text = text;
	script.size = strlen(text);
	output[0] = '\0';
	zassert_ok(script_start(&script));
}

void wait_for_end(void)
{
	zassert_ok(k_sem_take(&end_sem, K_SECONDS(10)), "the script does not end");
	zassert_equal(k_sem_take(&end_sem, K_MSEC(10)), -EAGAIN, "two reports");
	zassert_is_null(script_running());
}

void expect(const char *text, enum script_result result, const char *lines, const char *error)
{
	start(text);
	wait_for_end();
	zassert_equal(report.result, result, "%s: %s (%s)", text, script_result_name(report.result),
		      message);
	zassert_str_equal(output, lines, "%s: %s", text, output);
	zassert_equal(strncmp(message, error, strlen(error)), 0, "%s: %s", text, message);
	zassert_equal(message[0] == '\0', error[0] == '\0', "%s: %s", text, message);
}

/* A failed test must not disturb the next one. */
static void after(void *fixture)
{
	ARG_UNUSED(fixture);

	if (script_abort() == 0) {
		k_sem_take(&end_sem, K_SECONDS(5));
	}
	k_sem_reset(&end_sem);
}

ZTEST_SUITE(script, NULL, NULL, NULL, after, NULL);
