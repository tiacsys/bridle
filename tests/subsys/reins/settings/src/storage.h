/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_TESTS_SUBSYS_REINS_SETTINGS_STORAGE_H_
#define BRIDLE_TESTS_SUBSYS_REINS_SETTINGS_STORAGE_H_

#include <stddef.h>

/* The storage behind the settings: two values in RAM, "reins/language" and "other/value" */

/* Put a value into the storage, as if it had been saved before */
void storage_set(const char *value, size_t len);

/* Are these exactly the bytes of the stored language? */
bool storage_holds(const char *value, size_t len);

/* Is the stored language exactly this text? */
bool storage_has(const char *value);

/* Number of writes since the last reset, also those that have failed */
int storage_writes(void);

/* Let all writes fail from now on, or not any more */
void storage_fail(bool fail);

/* Let the next write wait until storage_release() */
void storage_block(void);
void storage_release(void);

/* Is a write waiting? */
bool storage_is_blocked(void);

/* Forget all values and counts */
void storage_reset(void);

/* How often the settings of others have been loaded */
int storage_others_loaded(void);

#endif /* BRIDLE_TESTS_SUBSYS_REINS_SETTINGS_STORAGE_H_ */
