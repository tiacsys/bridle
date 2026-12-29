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

/*
 * Like script_start(). It also writes the number of the run, before the script can run. The
 * number can be NULL.
 */
int script_start_run(const struct script *script, uint32_t *number);

/* The number of the current run, also while the listeners get its report */
uint32_t script_run_number(void);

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

/* Protects the running script and its status */
extern struct k_spinlock script_lock;

/*
 * These functions keep the status for other threads. Each function that runs side by
 * side has an index. The text wait must be a constant.
 */
#ifdef CONFIG_SCRIPT_STATUS
void script_status_phase(enum script_phase phase);
/* With the line 0, the status keeps the last line of this index. */
void script_status_set(size_t index, int line, const char *wait);
void script_status_clear(size_t index);

/*
 * These functions connect script.c and script_status.c. The caller holds script_lock.
 * script_status_core() writes the name and the member ending, and returns false if no
 * script runs.
 */
void script_status_reset(void);
bool script_status_core(struct script_status *status);
#else
static inline void script_status_reset(void)
{
}

static inline void script_status_phase(enum script_phase phase)
{
	ARG_UNUSED(phase);
}

static inline void script_status_set(size_t index, int line, const char *wait)
{
	ARG_UNUSED(index);
	ARG_UNUSED(line);
	ARG_UNUSED(wait);
}

static inline void script_status_clear(size_t index)
{
	ARG_UNUSED(index);
}
#endif

/* While the trace is on, the backend calls script_trace_line() before each line. */
#ifdef CONFIG_SCRIPT_TRACE
bool script_trace_is_on(void);
void script_trace_line(int line);
#else
static inline bool script_trace_is_on(void)
{
	return false;
}

static inline void script_trace_line(int line)
{
	ARG_UNUSED(line);
}
#endif

#endif /* BRIDLE_SUBSYS_SCRIPT_SCRIPT_BACKEND_H_ */
