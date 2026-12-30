/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_TESTS_SUBSYS_SCRIPT_RPC_COMMON_H_
#define BRIDLE_TESTS_SUBSYS_SCRIPT_RPC_COMMON_H_

#include <bridle/script/script.h>

#include "client.h"

/* Calls a method of the group script, and skips the events. */
#define CALL(_method, ...)                                                                         \
	call_script(_method, (const struct arg[]){__VA_ARGS__},                                    \
		    ARRAY_SIZE(((const struct arg[]){__VA_ARGS__})))
#define CALL_NONE(_method) call_script(_method, NULL, 0)

void call_script(const char *method, const struct arg *args, size_t count);
/* A method of a group of this test that controls something */
void call_other(void);

/* End the session of the last test, stop its script, and open a new session. */
void new_session(void);

/* Wait and send signs of life. */
void stay(int milliseconds);

/* Values of the last result */
int64_t result_int(const char *field);
bool result_bool(const char *field);
/* The text is valid until the next call of this function for the same buffer. */
const char *result_text(const char *field);
bool result_null(const char *field);
void expect_reason(const char *part);

/* Start a script and return the number of the run. */
uint32_t start_script(const char *name);
/* Wait until the run ends, and return its state. */
const char *wait_state(uint32_t run);

/* What all scripts printed, each line ends with "\n" */
extern char prints[256];

#endif /* BRIDLE_TESTS_SUBSYS_SCRIPT_RPC_COMMON_H_ */
