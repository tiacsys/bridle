/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_TESTS_SUBSYS_REINS_SHELL_SRC_COMMON_H_
#define BRIDLE_TESTS_SUBSYS_REINS_SHELL_SRC_COMMON_H_

/**
 * @brief Run a command in the shell and get its answer
 *
 * Fails the test if the answer is not exactly one line with the prefix.
 *
 * @param command  Command
 * @param expected Return value of the command
 *
 * @return The answer without the prefix, valid until the next command
 */
const char *run(const char *command, int expected);

/** @brief Setup of the suites, the shell starts in a thread of its own */
void *wait_for_shell(void);

/** @brief Fail the test if the last answer does not contain this text */
void expect(const char *text);

/** @brief Fail the test if the last answer contains this text */
void expect_not(const char *text);

#endif /* BRIDLE_TESTS_SUBSYS_REINS_SHELL_SRC_COMMON_H_ */
