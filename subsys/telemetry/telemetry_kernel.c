/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The group "kernel": CPU load and system heap.
 *
 * The CPU load comes from the statistics of the scheduler, and not from cpu_load_get() of
 * Zephyr. All users of that function share one window: each reset changes the values of the
 * others. With one CPU, the counters of the statistics only grow, so this file keeps its own
 * window.
 */

#include <zephyr/kernel.h>
#include <zephyr/sys/sys_heap.h>

#include <bridle/telemetry/telemetry.h>

#define HAS_HEAP (K_HEAP_MEM_POOL_SIZE > 0)

#if HAS_HEAP
/* The heap of k_malloc(). Zephyr has no function for its statistics. */
extern struct k_heap _system_heap;
#endif

/* The counters at the last sample */
static uint64_t busy_before;
static uint64_t all_before;

/* The load in per mille since the last call */
static int cpu_load(int32_t *load)
{
	struct k_thread_runtime_stats stats;
	uint64_t busy;
	uint64_t all;
	int rc = k_thread_runtime_stats_all_get(&stats);

	if (rc != 0) {
		return rc;
	}

	/* All cycles without the idle threads, and all cycles */
	busy = stats.total_cycles - busy_before;
	all = stats.execution_cycles - all_before;
	busy_before = stats.total_cycles;
	all_before = stats.execution_cycles;
	*load = all == 0 ? 0 : (int32_t)(busy * 1000 / all);

	return 0;
}

static int measure(void *values, bool first)
{
	int32_t *value = values;
	int rc = cpu_load(&value[0]);

	if (rc != 0) {
		return rc;
	}
	/* The window of the first call starts at the last reader. */
	if (first) {
		return -EAGAIN;
	}

#if HAS_HEAP
	struct sys_memory_stats heap;

	K_SPINLOCK(&_system_heap.lock) {
		rc = sys_heap_runtime_stats_get(&_system_heap.heap, &heap);
	}
	if (rc != 0) {
		return rc;
	}
	value[1] = heap.allocated_bytes;
	value[2] = heap.max_allocated_bytes;
#endif

	return 0;
}

#define CPU_CHANNEL TELEMETRY_CHANNEL("cpu load", "%", 0.1f, 0.0f)

#if HAS_HEAP
TELEMETRY_POLLED_GROUP_DEFINE(telemetry_kernel_group, "kernel", TELEMETRY_I32,
			      CONFIG_TELEMETRY_KERNEL_RATE_HZ, measure, CPU_CHANNEL,
			      TELEMETRY_CHANNEL("heap used", "B", 1.0f, 0.0f),
			      TELEMETRY_CHANNEL("heap peak", "B", 1.0f, 0.0f));
#else
TELEMETRY_POLLED_GROUP_DEFINE(telemetry_kernel_group, "kernel", TELEMETRY_I32,
			      CONFIG_TELEMETRY_KERNEL_RATE_HZ, measure, CPU_CHANNEL);
#endif
