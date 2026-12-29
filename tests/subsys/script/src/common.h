/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_TESTS_SUBSYS_SCRIPT_COMMON_H_
#define BRIDLE_TESTS_SUBSYS_SCRIPT_COMMON_H_

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <bridle/script/script.h>

/* All output of the last script, each line ends with "\n" */
extern char output[256];

/* The lines of all print() calls of the last script, each ends with "\n" */
extern char prints[128];

/* Number of lines from the trace. They are not part of the output. */
extern int trace_count;

/* Time in milliseconds for each line of the trace, after the first line of the output */
extern int trace_delay;

/* The first lines of the trace, each number ends with a space. */
extern char trace_lines[64];

/* The listener calls this function when the script prints "now". */
extern int (*request)(void);
extern int request_rc;

/* An interrupt reads the status all the time and looks for errors. */
void watch_status(void);
void end_watch_status(void);

/* The last report. The message is a copy. */
extern struct script_report report;
extern char message[CONFIG_SCRIPT_MESSAGE_SIZE];
extern int64_t report_time;

/* Start a text as a script with the name "test" */
void start(const char *text);

/* Wait for the end of the script and check that there is only one report */
void wait_for_end(void);

/* Run a text and compare the result, the output, and the start of the message */
void expect(const char *text, enum script_result result, const char *lines, const char *error);

#endif /* BRIDLE_TESTS_SUBSYS_SCRIPT_COMMON_H_ */
