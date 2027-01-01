/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BRIDLE_SUBSYS_REINS_REINS_PAGE_POOL_H_
#define BRIDLE_SUBSYS_REINS_REINS_PAGE_POOL_H_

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

#endif /* BRIDLE_SUBSYS_REINS_REINS_PAGE_POOL_H_ */
