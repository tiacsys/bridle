/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include <zephyr/sys/__assert.h>
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>

#include <bridle/reins/page.h>

#include "reins_page_pool.h"

BUILD_ASSERT(CONFIG_REINS_PAGE_POOL_SIZE % REINS_PAGE_STATE_ALIGN == 0,
	     "CONFIG_REINS_PAGE_POOL_SIZE must be a multiple of 8");

static uint8_t pool[CONFIG_REINS_PAGE_POOL_SIZE] __aligned(REINS_PAGE_STATE_ALIGN);

struct end {
	bool used;
	size_t size;
};

static struct end start_end;
static struct end far_end;

void *reins_page_pool_alloc(size_t size)
{
	struct end *end = !start_end.used ? &start_end : &far_end;
	struct end *other = end == &start_end ? &far_end : &start_end;
	size_t available = sizeof(pool) - (other->used ? other->size : 0);
	uint8_t *block;

	/* At least one unit, so that two blocks never have the same address. */
	size = ROUND_UP(MAX(size, 1), REINS_PAGE_STATE_ALIGN);
	if (end->used || size > available) {
		return NULL;
	}

	end->used = true;
	end->size = size;
	block = end == &start_end ? pool : pool + sizeof(pool) - size;
	memset(block, 0, size);

	return block;
}

void reins_page_pool_free(void *block)
{
	if (start_end.used && block == pool) {
		start_end.used = false;
	} else {
		__ASSERT_NO_MSG(far_end.used && block == pool + sizeof(pool) - far_end.size);
		far_end.used = false;
	}
}
