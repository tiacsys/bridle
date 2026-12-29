/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef LUA_TESTS_RUN_H_
#define LUA_TESTS_RUN_H_

#include <stdbool.h>
#include <stddef.h>

/** One file of the Lua tests in the firmware. */
struct test_file {
	const char *name;
	const char *data;
	size_t size;
};

/** Result of one test. */
struct test_result {
	bool passed;
	/** Highest use of the heap in bytes. */
	size_t peak;
	/** First line of the error message of a failed test. */
	char message[160];
};

/** Number of test files. */
size_t test_count(void);

/** Test file with the number @p index. */
const struct test_file *test_get(size_t index);

/**
 * Run a test in a new Lua state with an empty heap.
 *
 * @param test The test file.
 * @param quiet Drop the output of print().
 * @param result Where to put the result.
 */
void test_run(const struct test_file *test, bool quiet, struct test_result *result);

#endif /* LUA_TESTS_RUN_H_ */
