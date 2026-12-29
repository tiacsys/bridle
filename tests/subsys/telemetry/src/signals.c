/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Eight channels with 10, 50 and 100 Hz, and events. All sources are timer interrupts. */

#include <string.h>

#include "common.h"

#define EVENT_PERIOD 70000

struct source {
	struct k_timer timer;
	/* NULL: this source reports events. */
	const struct telemetry_group *group;
	uint32_t period;
	/* Time of the first item */
	uint64_t start;
	/* Reported items */
	uint32_t reported;
	/* Items that the reader got, or that the service reported as lost */
	uint32_t received;
	uint32_t lost;
};

static struct source sources[] = {
	{.group = &temperature, .period = TEMPERATURE_PERIOD},
	{.group = &position, .period = POSITION_PERIOD},
	{.group = &adc, .period = ADC_PERIOD},
	{.group = NULL, .period = EVENT_PERIOD},
};
static uint32_t longest_call;

static void report(struct k_timer *timer)
{
	struct source *source = CONTAINER_OF(timer, struct source, timer);
	uint64_t now = telemetry_now();
	uint32_t number = source->reported++;
	uint32_t before = k_cycle_get_32();

	if (number == 0) {
		source->start = now;
	}
	if (source->group == &temperature) {
		float raw[] = {number, number, number};

		telemetry_samples(source->group, now, raw, 1);
	} else if (source->group == &position) {
		int32_t raw = number;

		telemetry_samples(source->group, now, &raw, 1);
	} else if (source->group == &adc) {
		struct adc_sample raw = {{number, number, number, number}};

		telemetry_samples(source->group, now, &raw, 1);
	} else {
		telemetry_event(now, "test", "number", telemetry_integer(number));
	}
	longest_call = MAX(longest_call, k_cycle_get_32() - before);
}

static void start_sources(void)
{
	longest_call = 0;
	ARRAY_FOR_EACH_PTR(sources, source) {
		source->start = 0;
		source->reported = 0;
		source->received = 0;
		source->lost = 0;
		k_timer_init(&source->timer, report, NULL);
		k_timer_start(&source->timer, K_USEC(source->period), K_USEC(source->period));
	}
}

static void stop_sources(void)
{
	ARRAY_FOR_EACH_PTR(sources, source) {
		k_timer_stop(&source->timer);
	}
}

/* The first value of a sample, as a number */
static uint32_t sample_number(const struct telemetry_group *group, const uint8_t *raw)
{
	int16_t i16;
	int32_t i32;
	float f32;

	switch (group->type) {
	case TELEMETRY_I16:
		memcpy(&i16, raw, sizeof(i16));
		return i16;
	case TELEMETRY_I32:
		memcpy(&i32, raw, sizeof(i32));
		return i32;
	default:
		memcpy(&f32, raw, sizeof(f32));
		return f32;
	}
}

static void check_time(const struct source *source, uint32_t number, uint64_t at)
{
	zassert_within(at, source->start + (uint64_t)number * source->period,
		       CONFIG_TELEMETRY_TOLERANCE_US);
}

/* Each number must arrive one time, in order, or be in a report of lost items. */
static void check_message(void)
{
	const struct block *block = &message.message_block_m;
	const struct event *event = &message.message_event_m;
	const struct lost *lost = &message.message_lost_m;

	ARRAY_FOR_EACH_PTR(sources, source) {
		bool is_event = source->group == NULL;
		uint32_t next = source->received + source->lost;

		if (message.message_choice == message_event_m_c && is_event) {
			zassert_equal(event->event_value_int, next);
			check_time(source, next, event->event_at);
			source->received++;
		} else if (message.message_choice == message_block_m_c && !is_event &&
			   block->block_group == group_index(source->group)) {
			size_t size = source->group->channel_count *
				      TELEMETRY_TYPE_SIZE(source->group->type);
			size_t count = block->block_data.len / size;

			for (size_t i = 0; i < count; i++) {
				zassert_equal(sample_number(source->group,
							    &block->block_data.value[i * size]),
					      next + i);
				check_time(source, next + i,
					   block->block_at + i * block->block_period);
			}
			source->received += count;
		} else if (message.message_choice == message_lost_m_c &&
			   (is_event ? lost->lost_group_choice == lost_group_null_m_c
				     : lost->lost_group_choice == lost_group_uint_c &&
					       lost->lost_group_uint ==
						       group_index(source->group))) {
			check_time(source, next, lost->lost_first);
			check_time(source, next + lost->lost_count - 1, lost->lost_last);
			source->lost += lost->lost_count;
		}
	}
}

static void read_until(int64_t end)
{
	int size;

	do {
		size = read_message(K_MSEC(CONFIG_TELEMETRY_BLOCK_TIME_MS + 10));
		if (size > 0) {
			check_message();
		}
	} while (size > 0 && k_uptime_get() < end);
}

ZTEST(telemetry, test_eight_channels_arrive_complete)
{
	open_reader();
	start_sources();
	read_until(k_uptime_get() + 5000);
	stop_sources();
	read_until(INT64_MAX);
	ARRAY_FOR_EACH_PTR(sources, source) {
		zassert_true(source->reported >= 5000000 / source->period - 1);
		zassert_equal(source->received, source->reported);
		zassert_equal(source->lost, 0);
	}
}

/* The reader does not read for some time. The sources do not wait, and each item arrives or is
 * reported as lost.
 */
ZTEST(telemetry, test_reader_that_hangs)
{
	open_reader();
	start_sources();
	for (int i = 0; i < 3; i++) {
		read_until(k_uptime_get() + 300);
		k_msleep(4000);
	}
	read_until(k_uptime_get() + 1000);
	stop_sources();
	read_until(INT64_MAX);
	ARRAY_FOR_EACH_PTR(sources, source) {
		TC_PRINT("%u reported, %u lost\n", source->reported, source->lost);
		zassert_true(source->reported >= 13900000 / source->period - 1);
		zassert_true(source->lost > 0);
		zassert_equal(source->received + source->lost, source->reported);
	}
	TC_PRINT("longest call: %u us\n", k_cyc_to_us_ceil32(longest_call));
	zassert_true(k_cyc_to_us_ceil32(longest_call) < 1000);
}
