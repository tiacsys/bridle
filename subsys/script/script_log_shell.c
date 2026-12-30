/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The command "script log" */

#undef _POSIX_C_SOURCE
#define _POSIX_C_SOURCE 200809L
#include <time.h>

#include <zephyr/kernel.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/printk.h>

#include <bridle/script/log.h>

#include "script_log.h"

static const char *state_name(enum script_log_state state)
{
	if (state == SCRIPT_LOG_RUNNING) {
		return "running";
	}
	if (state == SCRIPT_LOG_REFUSED) {
		return script_result_name(SCRIPT_REFUSED);
	}
	if (state >= SCRIPT_LOG_NO_END) {
		return "no end";
	}

	return script_result_name((enum script_result)state);
}

/* A text of a script must not look like another line of the table. */
static void clean_text(char *text)
{
	for (; *text != '\0'; text++) {
		if ((uint8_t)*text < ' ' || *text == 0x7f) {
			*text = '?';
		}
	}
}

static void show(const struct shell *sh, struct script_log_record *record)
{
	uint32_t seconds = (uint32_t)(record->start_ms / MSEC_PER_SEC);
	char date[32] = "";

	if (record->date != 0) {
		time_t time = record->date;
		struct tm tm;

		/* Not strftime(), which adds much code. The casts give the compiler the sizes. */
		if (gmtime_r(&time, &tm) != NULL) {
			snprintk(date, sizeof(date), " %04u-%02u-%02u %02u:%02u:%02u",
				 (uint16_t)(tm.tm_year + 1900), (uint8_t)(tm.tm_mon + 1),
				 (uint8_t)tm.tm_mday, (uint8_t)tm.tm_hour, (uint8_t)tm.tm_min,
				 (uint8_t)tm.tm_sec);
		}
	}
	clean_text(record->name);
	clean_text(record->error);

	shell_print(sh, "%3u  %-12s %08x %3u %02u:%02u:%02u%s %6u.%u s  %s%s%s%s", record->number,
		    record->name, record->version, record->restart, seconds / 3600,
		    seconds / 60 % 60, seconds % 60, date, record->duration_ms / MSEC_PER_SEC,
		    record->duration_ms % MSEC_PER_SEC / 100, state_name(record->state),
		    record->prompt ? " (prompt)" : "", record->error[0] != '\0' ? ": " : "",
		    record->error);
	/* The values have no control characters, see script_params_format(). */
	if (record->params[0] != '\0') {
		shell_print(sh, "     params: %s", record->params);
	}
}

/* One shell at a time uses the record, so it is not on the stack. */
static struct script_log_record record;
static K_MUTEX_DEFINE(record_lock);

int script_log_command(const struct shell *sh, size_t argc, char **argv)
{
	uint32_t last = script_log_last();
	uint32_t number =
		(last > CONFIG_SCRIPT_LOG_RECORDS) ? last - CONFIG_SCRIPT_LOG_RECORDS + 1 : 1;

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	k_mutex_lock(&record_lock, K_FOREVER);
	shell_print(sh, "  #  script       version  restart start  duration  result");
	for (; number <= last; number++) {
		if (script_log_read(number, &record) == 0) {
			show(sh, &record);
		}
	}
	k_mutex_unlock(&record_lock);

	if (script_log_lost() > 0) {
		shell_warn(sh, "%u records could not be written", script_log_lost());
	}

	return 0;
}
