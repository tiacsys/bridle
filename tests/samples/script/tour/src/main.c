/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <bridle/script/script.h>

#include "heater.h"
#include "pump.h"

static K_SEM_DEFINE(ended_sem, 0, 1);
static enum script_result result;
static char message[CONFIG_SCRIPT_MESSAGE_SIZE];

static void ended(const struct script_report *report)
{
	result = report->result;
	strcpy(message, report->message);
	k_sem_give(&ended_sem);
}

SCRIPT_LISTENER_DEFINE(test_listener, NULL, ended);

ZTEST_SUITE(sample_tour, NULL, NULL, NULL, NULL, NULL);

ZTEST(sample_tour, test_arguments)
{
	/* 4294967297 is 1 in 32 bits. */
	static const char *const invalid[][2] = {
		{"heater.set()", "bad argument #1 to 'set' (number expected"},
		{"heater.set(-1)", "bad argument #1 to 'set' (the power must be"},
		{"heater.set(101)", "bad argument #1 to 'set' (the power must be"},
		{"heater.set(4294967297)", "bad argument #1 to 'set' (the power must be"},
		{"heater.set(1, 2)", "bad argument #2 to 'set' (too many arguments)"},
		{"heater.get(1)", "bad argument #1 to 'get' (too many arguments)"},
		{"pump.move()", "bad argument #1 to 'move' (number expected"},
		{"pump.move(0)", "bad argument #1 to 'move' (the volume must be"},
		{"pump.move(101)", "bad argument #1 to 'move' (the volume must be"},
		{"pump.move(4294967297)", "bad argument #1 to 'move' (the volume must be"},
		{"pump.move(1, 2)", "bad argument #2 to 'move' (too many arguments)"},
		{"pump.stop(1)", "bad argument #1 to 'stop' (too many arguments)"},
		{"pump.finished(1)", "bad argument #1 to 'finished' (too many arguments)"},
	};
	static struct script script = {.name = "test"};

	for (size_t i = 0; i < ARRAY_SIZE(invalid); i++) {
		script.text = invalid[i][0];
		script.size = strlen(script.text);
		zassert_ok(script_start(&script));
		zassert_ok(k_sem_take(&ended_sem, K_SECONDS(20)));
		zassert_equal(result, SCRIPT_FAILED, "%s", invalid[i][0]);
		zassert_not_null(strstr(message, invalid[i][1]), "%s: %s", invalid[i][0], message);
		zassert_equal(heater_get(), 0, "%s", invalid[i][0]);
		zassert_true(pump_finished(), "%s", invalid[i][0]);
	}
}
