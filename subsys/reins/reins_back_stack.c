/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/sys/__assert.h>
#include <zephyr/sys/util.h>

#include "reins_back_stack.h"

static struct reins_record records[CONFIG_REINS_BACK_STACK_SIZE];
static size_t count;

void reins_back_stack_push(const struct reins_record *record)
{
	if (count == ARRAY_SIZE(records)) {
		count--;
		memmove(&records[0], &records[1], count * sizeof(records[0]));
	}

	records[count] = *record;
	count++;
}

size_t reins_back_stack_count(void)
{
	return count;
}

const struct reins_record *reins_back_stack_at(size_t index)
{
	__ASSERT_NO_MSG(index < count);

	return &records[index];
}

const struct reins_record *reins_back_stack_top(void)
{
	return count > 0 ? &records[count - 1] : NULL;
}

void reins_back_stack_pop(void)
{
	if (count > 0) {
		count--;
	}
}

void reins_back_stack_clear(void)
{
	count = 0;
}
