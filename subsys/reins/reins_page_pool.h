/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_REINS_PAGE_POOL_H_
#define BRIDLE_SUBSYS_REINS_REINS_PAGE_POOL_H_

#include <stdbool.h>
#include <stddef.h>

/**
 * @brief Get zeroed memory for the state of a page
 *
 * There are at most two blocks, one at each end of the pool. So there is no
 * fragmentation. Sizes are rounded up to a multiple of 8, and to at least 8.
 *
 * @param size Size in bytes, can be 0
 *
 * @return The memory, or NULL if it does not fit or both ends are in use
 */
void *reins_page_pool_alloc(size_t size);

/** @brief Give back memory from reins_page_pool_alloc() */
void reins_page_pool_free(void *block);

/**
 * @brief Has nobody written to the part of the pool that no page uses?
 *
 * The pool checks this itself before each change, and logs an error.
 *
 * @return Always true without CONFIG_REINS_PAGE_POOL_CHECK
 */
bool reins_page_pool_is_intact(void);

#endif /* BRIDLE_SUBSYS_REINS_REINS_PAGE_POOL_H_ */
