/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_REINS_BACK_STACK_H_
#define BRIDLE_SUBSYS_REINS_REINS_BACK_STACK_H_

#include <stddef.h>
#include <stdint.h>

#include <zephyr/toolchain.h>

#include <bridle/reins/page.h>

/** @brief All that is needed to open a page again */
struct reins_record {
	const struct reins_page *page;
	size_t args_size;
	/** Position of the focus when the page was left */
	uint16_t focus;
	/** Number of steps back to the home page. It is set when the page opens. */
	uint8_t depth;
	uint8_t args[CONFIG_REINS_ARGS_SIZE] __aligned(REINS_PAGE_STATE_ALIGN);
};

/** @brief Add a record. If the stack is full, the oldest one is dropped. */
void reins_back_stack_push(const struct reins_record *record);

/** @brief Get the number of records */
size_t reins_back_stack_count(void);

/** @brief Get a record, 0 is the oldest one. The index must be less than the number of records. */
const struct reins_record *reins_back_stack_at(size_t index);

/** @brief Get the newest record, or NULL if the stack is empty */
const struct reins_record *reins_back_stack_top(void);

/** @brief Remove the newest record, if there is one */
void reins_back_stack_pop(void);

/** @brief Remove all records */
void reins_back_stack_clear(void);

#endif /* BRIDLE_SUBSYS_REINS_REINS_BACK_STACK_H_ */
