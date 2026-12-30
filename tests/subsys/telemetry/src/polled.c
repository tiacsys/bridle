/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Polled groups: the service calls their functions on the common time grid. */

#include <string.h>

#include <zephyr/sys/byteorder.h>

#include "common.h"

#define FAST_PERIOD 50000
#define SLOW_PERIOD 250000

/* At most this number of samples of a group in one test */
#define SAMPLES 64

struct probe {
	/* The group of the probe gives values only during its own tests. */
	bool on;
	uint32_t calls;
	uint32_t firsts;
	/* The function fails at this call. */
	uint32_t fail_at;
	/* The function waits this time, so that a test can act while it runs. */
	int32_t hold_ms;
	/* Times of the samples in the messages */
	uint64_t times[SAMPLES];
	size_t count;
};

static struct probe fast;
static struct probe slow;

static int measure(struct probe *probe, void *values, bool first)
{
	int32_t *value = values;

	probe->calls++;
	probe->firsts += first;
	if (probe->hold_ms > 0) {
		k_msleep(probe->hold_ms);
	}
	if (!probe->on || probe->calls == probe->fail_at) {
		return -EAGAIN;
	}
	*value = probe->calls;

	return 0;
}

static int fast_sample(void *values, bool first)
{
	return measure(&fast, values, first);
}

static int slow_sample(void *values, bool first)
{
	return measure(&slow, values, first);
}

TELEMETRY_POLLED_GROUP_DEFINE(polled_fast, "fast", TELEMETRY_I32, 20, fast_sample,
			      TELEMETRY_CHANNEL("calls", "", 1.0f, 0.0f));
TELEMETRY_POLLED_GROUP_DEFINE(polled_slow, "slow", TELEMETRY_I32, 4, slow_sample,
			      TELEMETRY_CHANNEL("calls", "", 1.0f, 0.0f));

static void reset(bool on)
{
	memset(&fast, 0, sizeof(fast));
	memset(&slow, 0, sizeof(slow));
	fast.on = on;
	slow.on = on;
}

void polled_off(void)
{
	fast.on = false;
	slow.on = false;
	fast.hold_ms = 0;
}

/* Read messages for this time, and keep the time of each sample. */
static void collect(int32_t ms)
{
	const struct block *block = &message.message_block_m;
	int64_t end = k_uptime_get() + ms;

	while (k_uptime_get() < end) {
		struct probe *probe;

		if (read_message(K_MSEC(end - k_uptime_get())) <= 0) {
			continue;
		}
		zassert_equal(message.message_choice, message_block_m_c);
		if (block->block_group == group_index(&polled_fast)) {
			probe = &fast;
		} else {
			zassert_equal(block->block_group, group_index(&polled_slow));
			probe = &slow;
		}
		for (size_t i = 0; i < block->block_data.len / sizeof(int32_t); i++) {
			zassert_true(probe->count < SAMPLES);
			probe->times[probe->count++] = block->block_at + i * block->block_period;
		}
	}
}

/* All times are on the grid, and each one is later than the one before. */
static void check_times(const struct probe *probe, uint32_t period)
{
	for (size_t i = 0; i < probe->count; i++) {
		zassert_equal(probe->times[i] % period, 0, "Not on the grid");
		if (i > 0) {
			zassert_true(probe->times[i] > probe->times[i - 1]);
		}
	}
}

/* Number of places where samples are missing */
static size_t gaps(const struct probe *probe, uint32_t period, uint64_t *largest)
{
	size_t number = 0;

	*largest = 0;
	for (size_t i = 1; i < probe->count; i++) {
		uint64_t step = probe->times[i] - probe->times[i - 1];

		number += step != period;
		*largest = MAX(*largest, step);
	}

	return number;
}

ZTEST(telemetry, test_polled_groups_share_the_time_grid)
{
	uint64_t largest;

	reset(true);
	open_reader();
	collect(1200);

	zassert_true(fast.count >= 18, "%zu samples", fast.count);
	zassert_true(slow.count >= 3, "%zu samples", slow.count);
	check_times(&fast, FAST_PERIOD);
	check_times(&slow, SLOW_PERIOD);
	zassert_equal(gaps(&fast, FAST_PERIOD, &largest), 0);
	zassert_equal(gaps(&slow, SLOW_PERIOD, &largest), 0);
	/* Each time of the slow group is a time of the fast group too. */
	for (size_t i = 0; i < slow.count; i++) {
		bool found = false;

		for (size_t j = 0; j < fast.count; j++) {
			found |= fast.times[j] == slow.times[i];
		}
		zassert_true(found || slow.times[i] > fast.times[fast.count - 1]);
	}
}

ZTEST(telemetry, test_no_function_runs_without_a_reader)
{
	uint32_t calls;

	reset(false);
	k_msleep(600);
	zassert_equal(fast.calls + slow.calls, 0);

	open_reader();
	k_msleep(600);
	zassert_true(fast.calls > 0);
	zassert_true(slow.calls > 0);
	zassert_equal(fast.firsts, 1);
	telemetry_close(&reader);

	calls = fast.calls + slow.calls;
	k_msleep(600);
	zassert_equal(fast.calls + slow.calls, calls);

	/* A new reader is a new start. */
	open_reader();
	k_msleep(600);
	zassert_equal(fast.firsts, 2);
	zassert_equal(slow.firsts, 2);
}

ZTEST(telemetry, test_a_failed_function_gives_a_gap)
{
	uint64_t largest;

	reset(true);
	fast.fail_at = 4;
	open_reader();
	collect(800);

	check_times(&fast, FAST_PERIOD);
	zassert_equal(gaps(&fast, FAST_PERIOD, &largest), 1);
	zassert_equal(largest, 2 * FAST_PERIOD);
}

static void block_the_queue(struct k_work *work)
{
	ARG_UNUSED(work);

	k_msleep(600);
}

ZTEST(telemetry, test_a_late_queue_gives_a_gap_and_no_burst)
{
	static K_WORK_DEFINE(blocker, block_the_queue);
	uint64_t largest;

	reset(true);
	open_reader();
	collect(300);
	zassert_true(k_work_submit(&blocker) > 0);
	collect(1000);

	check_times(&fast, FAST_PERIOD);
	zassert_equal(gaps(&fast, FAST_PERIOD, &largest), 1);
	zassert_true(largest >= 10 * FAST_PERIOD);
	/* A burst would call the function for the missed times. */
	zassert_true(fast.calls <= 16, "%u calls", fast.calls);
}

/* The close must not stop the reader that opens while the old one still runs. */
ZTEST(telemetry, test_open_again_while_a_function_runs)
{
	uint32_t calls;

	reset(true);
	fast.hold_ms = 20;
	open_reader();
	calls = fast.calls;
	while (fast.calls == calls) {
		k_msleep(1);
	}
	telemetry_close(&reader);
	open_reader();
	fast.hold_ms = 0;
	fast.count = 0;
	collect(700);

	zassert_true(fast.count >= 9, "%zu samples", fast.count);
	zassert_true(slow.count >= 2, "%zu samples", slow.count);
}

ZTEST(telemetry, test_open_and_close_fast)
{
	uint64_t largest;

	reset(true);
	for (int i = 0; i < 40; i++) {
		open_reader();
		k_usleep((i * 7300) % (2 * FAST_PERIOD));
		telemetry_close(&reader);
	}
	open_reader();
	telemetry_close(&reader);
	open_reader();
	fast.count = 0;
	slow.count = 0;
	collect(700);

	check_times(&fast, FAST_PERIOD);
	check_times(&slow, SLOW_PERIOD);
	zassert_true(fast.count >= 9, "%zu samples", fast.count);
	zassert_true(slow.count >= 2, "%zu samples", slow.count);
	zassert_equal(gaps(&fast, FAST_PERIOD, &largest), 0);
}
