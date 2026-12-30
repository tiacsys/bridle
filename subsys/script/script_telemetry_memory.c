/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The group "script" of the telemetry: the heap for scripts. */

#include <zephyr/kernel.h>

#include <bridle/script/script.h>
#include <bridle/telemetry/telemetry.h>

static int measure(void *values, bool first)
{
	int32_t *value = values;
	struct script_heap heap;

	ARG_UNUSED(first);

	/*
	 * This needs no lock. The counters are words in the static memory of the heap, also
	 * while the script allocates, or the engine initializes the heap for the next script.
	 */
	script_heap_get(&heap);
	value[0] = heap.used;
	/* The script can run between the two reads of the counters. */
	value[1] = MAX(heap.peak, heap.used);

	return 0;
}

TELEMETRY_POLLED_GROUP_DEFINE(script_telemetry_memory_group, "script", TELEMETRY_I32,
			      CONFIG_SCRIPT_TELEMETRY_MEMORY_RATE_HZ, measure,
			      TELEMETRY_CHANNEL("heap used", "B", 1.0f, 0.0f),
			      TELEMETRY_CHANNEL("heap peak", "B", 1.0f, 0.0f));
