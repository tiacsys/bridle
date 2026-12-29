/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Internal interface between the core of the script engine and the backend for
 * a language. It is not a public API and can change at any time.
 */

#ifndef BRIDLE_SUBSYS_SCRIPT_SCRIPT_BACKEND_H_
#define BRIDLE_SUBSYS_SCRIPT_SCRIPT_BACKEND_H_

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/toolchain.h>

#include <bridle/script/script.h>

/* The backend implements these functions. */

/*
 * Run a script in the thread of the engine, and return after its end. The
 * backend must do these steps:
 *
 * 1. Run the script. End it soon after script_must_end() returns true.
 * 2. Call script_teardown_begin(). If it returns true, run teardown(). End it
 *    soon after script_must_end() returns true.
 */
void script_backend_run(const struct script *script);

/* Any thread can call this function. */
void script_backend_heap_get(struct script_heap *heap);

/* The core implements these functions for the thread of the engine. */

/* True if the backend must end the current step. The backend calls it often. */
bool script_must_end(void);

/*
 * Wait until the time ends, or until something happens: a service calls
 * script_state_changed(), or script_must_end() becomes true. The function can also
 * return without a reason.
 */
void script_wait(k_timeout_t timeout);

/* A number that is different after each call of script_state_changed() */
uint32_t script_changes(void);

/* True if teardown() must run. The time limit for teardown() starts here. */
bool script_teardown_begin(void);

/* The script has an error. The first message becomes part of the report. */
void __printf_like(1, 2) script_fail(const char *fmt, ...);

/* The script wrote a line of text. */
void script_output(const char *line);

#endif /* BRIDLE_SUBSYS_SCRIPT_SCRIPT_BACKEND_H_ */
