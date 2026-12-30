/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Internal interface of the record of runs */

#ifndef BRIDLE_SUBSYS_SCRIPT_SCRIPT_LOG_H_
#define BRIDLE_SUBSYS_SCRIPT_SCRIPT_LOG_H_

#include <zephyr/shell/shell.h>

/* Forget what is in RAM, as a restart does. Only for tests. */
void script_log_forget(void);

/* The command "script log" */
int script_log_command(const struct shell *sh, size_t argc, char **argv);

/* The number of the record of the run that the engine runs now, or 0 without a record */
uint32_t script_log_current(void);

#endif /* BRIDLE_SUBSYS_SCRIPT_SCRIPT_LOG_H_ */
