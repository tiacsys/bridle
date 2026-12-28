/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_TESTS_SUBSYS_REINS_WIDGET_MEMORY_H_
#define BRIDLE_TESTS_SUBSYS_REINS_WIDGET_MEMORY_H_

#include <stddef.h>

/** @brief Get the size of all widget memory that is in use, in bytes */
size_t widget_memory_used(void);

/** @brief Use up all widget memory, except for one piece of this size */
void widget_memory_leave(size_t size);

/** @brief Release what widget_memory_leave() has used up */
void widget_memory_release(void);

#endif /* BRIDLE_TESTS_SUBSYS_REINS_WIDGET_MEMORY_H_ */
