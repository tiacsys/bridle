/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>

#include <lvgl.h>
#include <lvgl_mem.h>

#include "widget_memory.h"

static void *blocks[4096];
static size_t count;

size_t widget_memory_used(void)
{
	struct sys_memory_stats stats;

	zassert_ok(lvgl_heap_stats(&stats));

	return stats.allocated_bytes;
}

void widget_memory_leave(size_t size)
{
	void *hole = size > 0 ? lv_malloc(size) : NULL;

	zassert_true(size == 0 || hole != NULL);
	for (size_t block = 16384; block >= 8; block /= 2) {
		void *memory = lv_malloc(block);

		while (memory != NULL) {
			zassert_true(count < ARRAY_SIZE(blocks));
			blocks[count++] = memory;
			memory = lv_malloc(block);
		}
	}
	lv_free(hole);
}

void widget_memory_release(void)
{
	while (count > 0) {
		lv_free(blocks[--count]);
	}
}
