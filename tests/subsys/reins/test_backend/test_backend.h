/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_TESTS_SUBSYS_REINS_TEST_BACKEND_H_
#define BRIDLE_TESTS_SUBSYS_REINS_TEST_BACKEND_H_

#include <stdbool.h>

/** @brief Name of the page that is visible, such as "bake/main", or "" */
const char *test_backend_visible(void);

/** @brief Number of containers that exist */
int test_backend_containers(void);

/** @brief Let the next calls of container_create fail */
void test_backend_fail_create(int calls);

/** @brief Let the next calls of dialog_show fail, and dialog_fits as long as any is left */
void test_backend_fail_dialog(int calls);

/** @brief From now on, a page change takes until test_backend_end_transition(), or not any more */
void test_backend_transitions(bool on);

/** @brief End the transition, and wait for the UI thread */
void test_backend_end_transition(void);

/** @brief How often Reins has let the backend show the texts in another language */
int test_backend_language_changes(void);

/** @brief How often Reins has submitted work to the UI thread */
int test_backend_submitted(void);

/** @brief Does the calling thread hold the lock of the toolkit? */
bool test_backend_is_locked(void);

/** @brief Add an event to the trace, events are separated by a space */
void trace_add(const char *format, ...);

/** @brief Get the trace since the last call of trace_clear() */
const char *trace_get(void);

/** @brief Start a new trace */
void trace_clear(void);

#endif /* BRIDLE_TESTS_SUBSYS_REINS_TEST_BACKEND_H_ */
