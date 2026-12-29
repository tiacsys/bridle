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

/** @brief Does the calling thread hold the lock of the toolkit? */
bool test_backend_is_locked(void);

/** @brief Add an event to the trace, events are separated by a space */
void trace_add(const char *format, ...);

/** @brief Get the trace since the last call of trace_clear() */
const char *trace_get(void);

/** @brief Start a new trace */
void trace_clear(void);

#endif /* BRIDLE_TESTS_SUBSYS_REINS_TEST_BACKEND_H_ */
