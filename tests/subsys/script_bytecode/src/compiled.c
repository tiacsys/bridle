/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* A firmware without the parser. The build compiled the scripts. */

#include <string.h>

#include <zephyr/kernel.h>

#include "common.h"

#define OUTPUT "sum\t5050\t192\n"

/* The scripts of this test end faster. */
#define MAX_DURATION_MS 200

static uint8_t copy[1024] __aligned(4);
static size_t length;

/* Copy the compiled script "work" to a buffer that the test can change. */
static void load_work(void)
{
	const struct script *work = script_find("work");

	zassert_not_null(work);
	length = work->size;
	zassert_true(length < sizeof(copy), "%zu bytes", length);
	memcpy(copy, work->text, length);
}

/* The script must not run, and the report says why. */
static void refused(const void *data, size_t size, const char *why)
{
	zassert_equal(run_bytes(data, size), SCRIPT_FAILED);
	zassert_str_equal(output, "", "%s", output);
	zassert_not_null(strstr(message, why), "%s", message);
}

ZTEST(script_bytecode, test_run)
{
	zassert_equal(run(script_find("work")), SCRIPT_DONE, "%s", message);
	zassert_str_equal(output, OUTPUT);

	/* An error shows the line and the name of the variable. */
	zassert_equal(run(script_find("fault")), SCRIPT_FAILED);
	zassert_str_equal(message, "fault:3: attempt to index a nil value (local 'heater')");

	/* Without the alignment, Lua copies the code, and the script runs too. */
	load_work();
	memmove(&copy[1], copy, length);
	zassert_equal(run_bytes(&copy[1], length), SCRIPT_DONE, "%s", message);
	zassert_str_equal(output, OUTPUT);
}

ZTEST(script_bytecode, test_header)
{
	static const char text[] = "print('text')";
	static const char lua[] = "\x1bLua\x55\x00 bytecode of luac";
	static const struct {
		size_t offset;
		const char *why;
	} changes[] = {
		{1, "not a compiled script for this engine"},
		{4, "compiled for another version"},
		{5, "compiled for another version"},
		{6, "compiled for another version"},
		{7, "compiled with other settings"},
		{8, "another CONFIG_LUA_SHORT_STRING_LENGTH"},
		{9, "is damaged"},
		{12, "has a wrong length"},
		{16, "is damaged"},
		{20, "is damaged"},
	};

	refused(text, strlen(text), "Lua has no parser");
	refused(lua, sizeof(lua), "not a compiled script for this engine");
	ARRAY_FOR_EACH(changes, i) {
		load_work();
		copy[changes[i].offset] ^= 1;
		refused(copy, length, changes[i].why);
	}
}

ZTEST(script_bytecode, test_cut_off)
{
	load_work();
	for (size_t size = 1; size < length; size++) {
		refused(copy, size, "test: ");
	}
	/* More bytes than the header says */
	refused(copy, length + 1, "has a wrong length");
}

/* The same numbers in each run */
static uint32_t next_random(void)
{
	static uint32_t state = 1;

	state ^= state << 13;
	state ^= state >> 17;
	state ^= state << 5;

	return state;
}

/* Change 1 or 4 bytes of the file. No file can run. */
ZTEST(script_bytecode, test_changed_bytes)
{
	load_work();
	for (int file = 0; file < 3000; file++) {
		const int count = (file % 2 == 0) ? 1 : 4;
		size_t offsets[4];
		uint8_t before[4];

		for (int i = 0; i < count; i++) {
			bool again;

			do {
				offsets[i] = next_random() % length;
				again = false;
				for (int j = 0; j < i; j++) {
					again = again || offsets[j] == offsets[i];
				}
			} while (again);
			before[i] = copy[offsets[i]];
			copy[offsets[i]] ^= 1 + next_random() % 255;
		}

		zassert_equal(run_bytes(copy, length), SCRIPT_FAILED, "file %d: %s", file, message);
		zassert_str_equal(output, "", "file %d", file);

		for (int i = 0; i < count; i++) {
			copy[offsets[i]] = before[i];
		}
	}
}

/* Each script prints "ready" and then tries to run forever, as in the engine tests. */
static void end_all(int (*end_it)(void), enum script_result expected, const char *lines)
{
	int count = 0;

	STRUCT_SECTION_FOREACH(script, script) {
		int64_t begin;

		if (strncmp(script->name, "endless_", strlen("endless_")) != 0) {
			continue;
		}

		output[0] = '\0';
		zassert_ok(script_start(script));
		zassert_true(WAIT_FOR(output[0] != '\0', 5000000, k_msleep(1)), "%s", script->name);
		k_msleep(100);
		count++;
		/* Without a garbage collection, some scripts end with an error. */
		if (IS_ENABLED(CONFIG_SCRIPT_LUA_GC_OFF) && script_running() == NULL) {
			zassert_equal(wait_end(), SCRIPT_FAILED, "%s", script->name);
			zassert_true(strstr(message, "not enough memory") != NULL ||
					     strstr(message, "the garbage collection is off") !=
						     NULL,
				     "%s: %s", script->name, message);
			continue;
		}
		begin = k_uptime_get();
		zassert_ok(end_it(), "%s: %s", script->name, message);
		zassert_equal(wait_end(), expected, "%s: %s", script->name, message);
		zassert_str_equal(output, lines, "%s", script->name);
		zassert_true(report_time - begin < MAX_DURATION_MS, "%s", script->name);
	}
	zassert_true(count > 40, "%d scripts", count);
}

ZTEST(script_bytecode, test_abort)
{
	end_all(script_abort, SCRIPT_ABORTED, "ready\n");
}

ZTEST(script_bytecode, test_stop)
{
	end_all(script_stop, SCRIPT_STOPPED, "ready\nteardown\n");
}
