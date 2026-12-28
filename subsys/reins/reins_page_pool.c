/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#ifdef CONFIG_ASAN
#include <sanitizer/asan_interface.h>
#endif

#include <zephyr/logging/log.h>
#include <zephyr/sys/__assert.h>
#include <zephyr/sys/util.h>
#include <zephyr/toolchain.h>

#include <bridle/reins/page.h>

#include "reins_page_pool.h"

LOG_MODULE_DECLARE(reins, CONFIG_REINS_LOG_LEVEL);

BUILD_ASSERT(CONFIG_REINS_PAGE_POOL_SIZE % REINS_PAGE_STATE_ALIGN == 0,
	     "CONFIG_REINS_PAGE_POOL_SIZE must be a multiple of 8");

/* Neither zero nor a valid pointer, and easy to recognize in a debugger */
#define UNUSED_PATTERN 0xa5

static uint8_t pool[CONFIG_REINS_PAGE_POOL_SIZE] __aligned(REINS_PAGE_STATE_ALIGN);

struct end {
	bool used;
	size_t size;
};

static struct end start_end;
static struct end far_end;

/*
 * Memory that no page uses. The address sanitizer reports every access to it at once. The
 * pattern works on every device, but only tells later that somebody has written.
 */

static void lock_unused(uint8_t *block, size_t size)
{
	if (IS_ENABLED(CONFIG_REINS_PAGE_POOL_CHECK)) {
		memset(block, UNUSED_PATTERN, size);
	}
#ifdef CONFIG_ASAN
	__asan_poison_memory_region(block, size);
#endif
}

static void unlock(uint8_t *block, size_t size)
{
#ifdef CONFIG_ASAN
	__asan_unpoison_memory_region(block, size);
#else
	ARG_UNUSED(block);
	ARG_UNUSED(size);
#endif
}

static uint8_t *unused_start(void)
{
	return pool + (start_end.used ? start_end.size : 0);
}

static uint8_t *unused_end(void)
{
	return pool + sizeof(pool) - (far_end.used ? far_end.size : 0);
}

bool reins_page_pool_is_intact(void)
{
	if (!IS_ENABLED(CONFIG_REINS_PAGE_POOL_CHECK)) {
		return true;
	}

	for (const uint8_t *byte = unused_start(); byte < unused_end(); byte++) {
		if (*byte != UNUSED_PATTERN) {
			return false;
		}
	}

	return true;
}

/* Call this before the unused part changes. */
static void check(void)
{
	static bool initialized;

	if (!initialized) {
		initialized = true;
		lock_unused(pool, sizeof(pool));
	}

	if (!reins_page_pool_is_intact()) {
		LOG_ERR("Something has written to the state of a page that is closed");
		/* Report it only once. */
		lock_unused(unused_start(), unused_end() - unused_start());
	}
}

void *reins_page_pool_alloc(size_t size)
{
	struct end *end = !start_end.used ? &start_end : &far_end;
	/* At least one unit, so that two blocks never have the same address. */
	size_t rounded = ROUND_UP(MAX(size, 1), REINS_PAGE_STATE_ALIGN);
	uint8_t *block;

	check();
	if (end->used || rounded > (size_t)(unused_end() - unused_start())) {
		return NULL;
	}

	block = end == &start_end ? pool : pool + sizeof(pool) - rounded;
	end->used = true;
	end->size = rounded;
	/* Only what the page has asked for, the sanitizer then also finds an overflow. */
	unlock(block, size);
	memset(block, 0, size);

	return block;
}

void reins_page_pool_free(void *block)
{
	struct end *end = start_end.used && block == pool ? &start_end : &far_end;

	__ASSERT_NO_MSG(end->used &&
			(end == &start_end || block == pool + sizeof(pool) - far_end.size));

	check();
	end->used = false;
	lock_unused(block, end->size);
}
