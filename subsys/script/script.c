/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <stdarg.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/printk.h>

#include <bridle/script/script.h>

#include "script_backend.h"

BUILD_ASSERT(CONFIG_SCRIPT_THREAD_PRIORITY < CONFIG_NUM_PREEMPT_PRIORITIES,
	     "This priority belongs to the idle thread");

struct k_spinlock script_lock;

static const struct script *running;
/* The number of the last start */
static uint32_t starts;
static atomic_t stop_request;
static atomic_t abort_request;
/* The prompt ends without teardown(), so it is too late for a stop. */
static bool leaves_prompt;
/* teardown() of the running script began. */
static bool teardown_runs;
static K_SEM_DEFINE(start_sem, 0, 1);
static K_SEM_DEFINE(wake_sem, 0, 1);
static atomic_t changes;
#ifdef CONFIG_SCRIPT_TRACE
static atomic_t trace;
#endif

/* Only the thread of the engine uses these variables. */
static struct {
	char message[CONFIG_SCRIPT_MESSAGE_SIZE];
	k_timepoint_t teardown_end;
	uint32_t number;
	bool in_teardown;
	bool failed;
	/* The values of the start do not fit, see script_refuse(). */
	bool refused;
	bool aborted;
	/* The trace used the time of teardown(), thus it is off until the end. */
	bool trace_ended;
} run;

const struct script *script_find(const char *name)
{
	STRUCT_SECTION_FOREACH(script, script) {
		if (strcmp(script->name, name) == 0) {
			return script;
		}
	}

	return NULL;
}

const struct script *script_running(void)
{
	const struct script *script = NULL;

	K_SPINLOCK(&script_lock) {
		script = running;
	}

	return script;
}

bool script_run_get(char *name, size_t size, uint32_t *number)
{
	bool runs = false;

	K_SPINLOCK(&script_lock) {
		*number = starts;
		if (running != NULL) {
			strncpy(name, running->name, size - 1);
			name[size - 1] = '\0';
			runs = true;
		}
	}

	return runs;
}

static bool is_valid(const struct script *script)
{
	return script != NULL && script->name != NULL && script->text != NULL;
}

static int start(const struct script *script, const struct script_param *params, size_t count,
		 script_repl_write_t write, uint32_t *number)
{
	int rc = -EBUSY;

	K_SPINLOCK(&script_lock) {
		if (running == NULL) {
			running = script;
			starts++;
			if (number != NULL) {
				*number = starts;
			}
			atomic_clear(&stop_request);
			atomic_clear(&abort_request);
			leaves_prompt = false;
			teardown_runs = false;
			script_params_store(params, count);
			script_status_reset();
			script_repl_open(write);
			rc = 0;
		}
	}

	if (rc == 0) {
		k_sem_give(&start_sem);
	}

	return rc;
}

int script_start_params(const struct script *script, const struct script_param *params,
			size_t count, uint32_t *number)
{
	int rc = is_valid(script) ? script_params_check(params, count) : -EINVAL;

	return rc == 0 ? start(script, params, count, NULL, number) : rc;
}

int script_start(const struct script *script)
{
	return script_start_params(script, NULL, 0, NULL);
}

uint32_t script_run_number(void)
{
	return run.number;
}

#ifdef CONFIG_SCRIPT_REPL
int script_repl_start_run(const struct script *script, script_repl_write_t write, uint32_t *number)
{
	if (script == NULL) {
		script = &script_repl_script;
	} else if (!is_valid(script)) {
		return -EINVAL;
	}

	return write != NULL ? start(script, NULL, 0, write, number) : -EINVAL;
}

int script_repl_start(const struct script *script, script_repl_write_t write)
{
	return script_repl_start_run(script, write, NULL);
}

bool script_end_requested(void)
{
	return atomic_get(&abort_request) != 0 || atomic_get(&stop_request) != 0;
}

void script_wake(void)
{
	k_sem_give(&wake_sem);
}
#endif

/* Without a number, the request is for the script that runs. */
static int request(atomic_t *flag, const uint32_t *number)
{
	int rc = -ESRCH;

	K_SPINLOCK(&script_lock) {
		if (running != NULL && (number == NULL || *number == starts) &&
		    (flag == &abort_request || !leaves_prompt)) {
			atomic_set(flag, 1);
			rc = 0;
		}
	}
	k_sem_give(&wake_sem);

	return rc;
}

int script_stop(void)
{
	return request(&stop_request, NULL);
}

int script_abort(void)
{
	return request(&abort_request, NULL);
}

int script_stop_run(uint32_t number)
{
	return request(&stop_request, &number);
}

int script_abort_run(uint32_t number)
{
	return request(&abort_request, &number);
}

int script_abort_before_teardown(uint32_t number)
{
	int rc = -ESRCH;

	K_SPINLOCK(&script_lock) {
		if (running != NULL && number == starts && !teardown_runs) {
			atomic_set(&abort_request, 1);
			rc = 0;
		}
	}
	k_sem_give(&wake_sem);

	return rc;
}

void script_state_changed(void)
{
	atomic_inc(&changes);
	k_sem_give(&wake_sem);
}

void script_heap_get(struct script_heap *heap)
{
	script_backend_heap_get(heap);
}

#ifdef CONFIG_SCRIPT_STATUS
bool script_status_core(struct script_status *status)
{
	if (running == NULL) {
		return false;
	}

	/* The name can become invalid when the script ends, thus copy it. */
	strncpy(status->name, running->name, sizeof(status->name) - 1);
	status->ending = atomic_get(&abort_request) != 0 ||
			 (status->phase != SCRIPT_PHASE_TEARDOWN && atomic_get(&stop_request) != 0);

	return true;
}

const char *script_phase_name(enum script_phase phase)
{
	static const char *const names[] = {
		[SCRIPT_PHASE_LOAD] = "load",   [SCRIPT_PHASE_SETUP] = "setup",
		[SCRIPT_PHASE_MAIN] = "main",   [SCRIPT_PHASE_TEARDOWN] = "teardown",
		[SCRIPT_PHASE_REPL] = "prompt",
	};

	return names[phase];
}
#endif

const char *script_result_name(enum script_result result)
{
	static const char *const names[] = {
		[SCRIPT_DONE] = "done",       [SCRIPT_FAILED] = "failed",
		[SCRIPT_STOPPED] = "stopped", [SCRIPT_ABORTED] = "aborted",
		[SCRIPT_REFUSED] = "refused",
	};

	return names[result];
}

/*
 * A slow console must not prevent that teardown() switches the outputs off. If the time
 * is over while the trace is on, teardown() gets its time again, but without the trace.
 */
static bool end_trace(void)
{
	if (!script_trace_is_on()) {
		return false;
	}

	script_output("trace: off, because teardown() reached its time limit");
	run.trace_ended = true;
	run.teardown_end = sys_timepoint_calc(K_MSEC(CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS));

	return true;
}

bool script_must_end(void)
{
	if (atomic_get(&abort_request) != 0) {
		run.aborted = true;
	} else if (!run.in_teardown) {
		return atomic_get(&stop_request) != 0 || script_repl_cancelled();
	} else if (!run.aborted && sys_timepoint_expired(run.teardown_end) && !end_trace()) {
		script_fail("teardown() took more than %d ms", CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS);
		run.aborted = true;
	}

	return run.aborted;
}

uint32_t script_changes(void)
{
	return (uint32_t)atomic_get(&changes);
}

void script_wait(k_timeout_t timeout)
{
	k_timepoint_t end = sys_timepoint_calc(timeout);

	if (run.in_teardown && sys_timepoint_cmp(run.teardown_end, end) < 0) {
		end = run.teardown_end;
	}
	(void)k_sem_take(&wake_sem, sys_timepoint_timeout(end));
}

bool script_wait_is_over(void)
{
	return k_sem_count_get(&wake_sem) != 0;
}

bool script_teardown_begin(void)
{
	bool aborted;

	/* In one step with the check, see script_abort_before_teardown(). */
	K_SPINLOCK(&script_lock) {
		aborted = atomic_get(&abort_request) != 0;
		teardown_runs = !aborted;
	}
	if (aborted) {
		run.aborted = true;
		return false;
	}
	/* The user can leave the prompt, and all outputs stay as they are. */
	K_SPINLOCK(&script_lock) {
		leaves_prompt = script_repl_is_open() && atomic_get(&stop_request) == 0;
	}
	if (leaves_prompt) {
		return false;
	}

	script_status_phase(SCRIPT_PHASE_TEARDOWN);
	run.in_teardown = true;
	run.teardown_end = sys_timepoint_calc(K_MSEC(CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS));

	return true;
}

void script_output(const char *line)
{
	const struct script *script = script_running();

	STRUCT_SECTION_FOREACH(script_listener, listener) {
		if (listener->output != NULL) {
			listener->output(script, line);
		}
	}
}

void script_print(const char *line)
{
	const struct script *script = script_running();

	/* All of these calls come first, because an output can take long. */
	STRUCT_SECTION_FOREACH(script_listener, listener) {
		if (listener->print != NULL) {
			listener->print(script, line);
		}
	}
	script_output(line);
}

#ifdef CONFIG_SCRIPT_TRACE
void script_trace_set(bool on)
{
	atomic_set(&trace, on);
}

bool script_trace_is_on(void)
{
	return atomic_get(&trace) != 0 && !run.trace_ended;
}

void script_trace_line(int line)
{
	char text[sizeof("trace: line -2147483648")];

	snprintk(text, sizeof(text), "trace: line %d", line);
	script_output(text);
}
#endif

static void fail(const char *fmt, va_list ap)
{
	char later[CONFIG_SCRIPT_MESSAGE_SIZE];

	vsnprintk(run.failed ? later : run.message, sizeof(later), fmt, ap);

	/* The report has space for one message only. */
	if (run.failed) {
		script_output(later);
	}
	run.failed = true;
}

void script_fail(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	fail(fmt, ap);
	va_end(ap);
}

#ifdef CONFIG_SCRIPT_PARAMS
void script_refuse(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	fail(fmt, ap);
	va_end(ap);
	run.refused = true;
}
#endif

/* The requests count, because they can come after the last step of the script. */
static enum script_result get_result(void)
{
	if (run.aborted || atomic_get(&abort_request) != 0) {
		return SCRIPT_ABORTED;
	}
	/* Before SCRIPT_FAILED: main() did not run, also if teardown() then fails. */
	if (run.refused) {
		return SCRIPT_REFUSED;
	}
	if (run.failed) {
		return SCRIPT_FAILED;
	}

	return atomic_get(&stop_request) != 0 ? SCRIPT_STOPPED : SCRIPT_DONE;
}

static void engine(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	while (true) {
		struct script_report report;
		int64_t start;

		k_sem_take(&start_sem, K_FOREVER);
		memset(&run, 0, sizeof(run));
		run.number = starts;

		report.script = script_running();
		report.prompt = script_repl_is_open();
		STRUCT_SECTION_FOREACH(script_listener, listener) {
			if (listener->started != NULL) {
				listener->started(report.script);
			}
		}

		start = k_uptime_get();
		script_backend_run(report.script);

		report.message = run.message;
		report.duration_ms = (uint32_t)k_uptime_delta(&start);
		report.end_ticks = k_uptime_ticks();
		script_backend_heap_get(&report.heap);

		/*
		 * From here on, a listener or another thread can start a script. A request
		 * comes before the result or gets an error.
		 */
		K_SPINLOCK(&script_lock) {
			report.result = get_result();
			running = NULL;
		}

		STRUCT_SECTION_FOREACH(script_listener, listener) {
			if (listener->ended != NULL) {
				listener->ended(&report);
			}
		}
	}
}

K_THREAD_DEFINE(script_engine, CONFIG_SCRIPT_STACK_SIZE, engine, NULL, NULL, NULL,
		K_PRIO_PREEMPT(CONFIG_SCRIPT_THREAD_PRIORITY), 0, 0);
