/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>

#include <bridle/script/script.h>

extern char output[64];
extern char message[CONFIG_SCRIPT_MESSAGE_SIZE];
extern int64_t report_time;

/* Start a script and wait for its end. */
enum script_result run(const struct script *script);
/* Run bytes as a script with the name "test". */
enum script_result run_bytes(const void *data, size_t size);
/* Wait for the end of the running script. */
enum script_result wait_end(void);
