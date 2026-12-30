/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Connects the script engine to the telemetry. The engine does not know this file.
 *
 * The name, the number, the values, the error and the end of a run are states: a script that
 * prints too much can fill the buffer for events, but the last value of a state still arrives.
 * A reader that comes later gets them too. A state for each parameter would cost much memory
 * and space in the first message. Thus one state has all values, and each value also has an
 * event of its own, with more space.
 */

#include <bridle/script/script.h>
#include <bridle/telemetry/telemetry.h>

#include "script_backend.h"

#define SOURCE "script"

/* The name of the running script, or null. The kind says how it runs. */
TELEMETRY_STATE_DEFINE(script_start_state, SOURCE, "start");
TELEMETRY_STATE_DEFINE(script_prompt_state, SOURCE, "prompt");
/* The number of the last run since the start of the device */
TELEMETRY_STATE_DEFINE(script_run_state, SOURCE, "run");
/* The values of the parameters of the last run, or null without parameters */
TELEMETRY_STATE_DEFINE(script_params_state, SOURCE, "params");
/* The error message of the last run, or null */
TELEMETRY_STATE_DEFINE(script_error_state, SOURCE, "error");
/* The result of the last run, or null while a script runs */
TELEMETRY_STATE_DEFINE(script_end_state, SOURCE, "end");

/*
 * The linker sorts the listeners by name. Thus the run log wrote its record before, and the
 * time is close to the start of the script. If a listener with a later name has a slow
 * function for the start, the script starts later than this time.
 */
static void started(const struct script *script)
{
	uint64_t now = telemetry_now();

	telemetry_state_set(&script_end_state, now, telemetry_null());
	telemetry_state_set(&script_error_state, now, telemetry_null());
	telemetry_state_set(&script_params_state, now, telemetry_null());
	telemetry_state_set(&script_run_state, now, telemetry_integer(script_run_number()));
	telemetry_state_set(script_repl_is_open() ? &script_prompt_state : &script_start_state, now,
			    telemetry_text(script->name));
}

static void print(const struct script *script, const char *line)
{
	ARG_UNUSED(script);

	telemetry_event(telemetry_now(), SOURCE, "print", telemetry_text(line));
}

static void ended(const struct script_report *report)
{
	uint64_t at = k_ticks_to_us_floor64(report->end_ticks);

	/* Without this change, the same name would be no change at the next start. */
	telemetry_state_set(report->prompt ? &script_prompt_state : &script_start_state, at,
			    telemetry_null());
	if (report->message[0] != '\0') {
		telemetry_state_set(&script_error_state, at, telemetry_text(report->message));
	}
	telemetry_state_set(&script_end_state, at,
			    telemetry_text(script_result_name(report->result)));
}

SCRIPT_LISTENER_PRINT_DEFINE(script_telemetry, started, print, ended);

#ifdef CONFIG_SCRIPT_PARAMS
static void params(const struct script *script, const struct script_param *list, size_t count)
{
	/* Only the thread of the engine uses this buffer. It can be too large for its stack. */
	static char text[CONFIG_TELEMETRY_TEXT_SIZE + 1];
	uint64_t now = telemetry_now();

	ARG_UNUSED(script);

	for (size_t i = 0; i < count; i++) {
		script_params_format(&list[i], 1, text, sizeof(text));
		/* Also after many lines of print(): these events are part of the run. */
		telemetry_event_rare(now, SOURCE, "param", telemetry_text(text));
	}
	script_params_format(list, count, text, sizeof(text));
	telemetry_state_set(&script_params_state, now, telemetry_text(text));
}

SCRIPT_LISTENER_PARAMS_DEFINE(script_telemetry_params, params);
#endif
