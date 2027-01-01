/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The standard input of the PC. The simulator compiles this with the C library of the PC. */

#ifndef BRIDLE_SUBSYS_REINS_REINS_SHELL_TIME_BOTTOM_H_
#define BRIDLE_SUBSYS_REINS_REINS_SHELL_TIME_BOTTOM_H_

/** @brief Stop the simulator until there is input. If the input has ended, the simulator ends. */
void reins_shell_time_wait_bottom(void);

#endif /* BRIDLE_SUBSYS_REINS_REINS_SHELL_TIME_BOTTOM_H_ */
