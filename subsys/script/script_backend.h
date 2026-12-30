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
 * As script_abort_run(), but without an effect if teardown() of this run already began. It has
 * a time limit of its own.
 */
int script_abort_before_teardown(uint32_t number);

/* The size of the file of a script, and the CRC-32 of its text, as script_fs.c reads it */
int script_fs_version(const char *name, uint32_t *size, uint32_t *version);

/* The check of script_start_params() for the values */
int script_params_check(const struct script_param *params, size_t count);

/* Copy checked values for the next run. Call it with script_lock. */
void script_params_store(const struct script_param *params, size_t count);

/* The values of the running script. Each text ends with a zero byte. */
const struct script_param *script_params_of_run(size_t *count);

/*
 * Write "name=value name=value" for the record and the telemetry, with texts in
 * quotes. If the list does not fit into the buffer, it ends with "...".
 */
void script_params_format(const struct script_param *params, size_t count, char *buffer,
			  size_t size);

/* Give the values that the backend checked to the listeners. */
void script_params_report(const struct script *script, const struct script_param *params,
			  size_t count);

/* The number of the current run, also while the listeners get its report */
uint32_t script_run_number(void);

/*
 * The name of the running script and the number of the last start, in one step. Return false
 * if no script runs. A long name is cut. The name stays unchanged then.
 */
bool script_run_get(char *name, size_t size, uint32_t *number);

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

/* True if script_wait() would return at once, because something happened. */
bool script_wait_is_over(void);

/* True if teardown() must run. The time limit for teardown() starts here. */
bool script_teardown_begin(void);

/*
 * A value of the start does not fit, see SCRIPT_REFUSED. The message is as for
 * script_fail().
 */
void __printf_like(1, 2) script_refuse(const char *fmt, ...);

/* The script has an error. The first message becomes part of the report. */
void __printf_like(1, 2) script_fail(const char *fmt, ...);

/* The script wrote a line of text, but not with print(). */
void script_output(const char *line);

/* The script called print(). This includes script_output(). */
void script_print(const char *line);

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
/* The garbage collector did a step, and it delayed the script by this time. */
void script_status_collection(uint32_t pause_us, bool complete);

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

static inline void script_status_collection(uint32_t pause_us, bool complete)
{
	ARG_UNUSED(pause_us);
	ARG_UNUSED(complete);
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

#ifdef CONFIG_SCRIPT_REPL
/* The script of a prompt without a script. It has no text. */
extern const struct script script_repl_script;

/* script.c calls this for each new script, with NULL if the script has no prompt. */
void script_repl_open(script_repl_write_t write);

/* True if the running script is a prompt */
bool script_repl_is_open(void);

/* Like script_start_run(), but for script_repl_start() */
int script_repl_start_run(const struct script *script, script_repl_write_t write, uint32_t *number);

/* True after script_stop() or script_abort() */
bool script_end_requested(void);

/* True after Ctrl+C, until the next call of script_repl_read() */
bool script_repl_cancelled(void);

/*
 * Read a line for the prompt. With more, the line continues the last input. The result is
 * the complete input, each line ends with "\n". It is NULL if the prompt must end.
 */
const char *script_repl_read(bool more, const char *prompt, const char *next_prompt, size_t *size);

/* After an error, forget what already arrived, for example the rest of a paste. */
void script_repl_drop_input(void);

/* Ignore all input until Ctrl+C, script_stop() or script_abort(), and tell this to the user. */
void script_repl_lock(void);

/* Wake script_wait(). */
void script_wake(void);
#else
static inline void script_repl_open(script_repl_write_t write)
{
	ARG_UNUSED(write);
}

static inline bool script_repl_is_open(void)
{
	return false;
}

static inline bool script_repl_cancelled(void)
{
	return false;
}
#endif

#endif /* BRIDLE_SUBSYS_SCRIPT_SCRIPT_BACKEND_H_ */
