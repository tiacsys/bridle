/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Readers open and close at any time, while interrupts and a thread report data. */

#include "common.h"

#define SESSIONS 300

static K_THREAD_STACK_DEFINE(reader_stack, 4096);
static K_THREAD_STACK_DEFINE(source_stack, 2048);
static struct k_thread reader_thread;
static struct k_thread source_thread;
static struct k_timer adc_timer;
static struct k_timer event_timer;
static struct telemetry_reader current;
static atomic_t stop;
static uint32_t messages;
static uint32_t sessions;
static uint32_t losses;
/* The first problem. An assertion in another thread does not end the test. */
static const char *problem;
static uint32_t seed;

static uint32_t next_random(uint32_t limit)
{
	seed = seed * 1103515245U + 12345U;

	return (seed >> 16) % limit;
}

static void report_samples(struct k_timer *timer)
{
	static uint32_t number;
	static uint64_t at;
	struct adc_sample raw[ADC_BLOCK] = {0};
	/* Most calls start and finish a block. */
	size_t count = 1 + number++ % ADC_BLOCK;

	ARG_UNUSED(timer);
	telemetry_samples(&adc, at, raw, count);
	at += count * ADC_PERIOD;
}

static void report_event(struct k_timer *timer)
{
	static uint32_t number;

	ARG_UNUSED(timer);
	telemetry_event(number, "test", "number", telemetry_integer(number));
	telemetry_state_set(&pump_state, number, telemetry_integer(number));
	number++;
}

static void report_from_thread(void *p1, void *p2, void *p3)
{
	int32_t number = 0;
	uint32_t calls = 0;

	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);
	while (!atomic_get(&stop)) {
		int32_t raw[CONFIG_TELEMETRY_BLOCK_SIZE / sizeof(int32_t) - 1] = {0};

		telemetry_samples(&position, (uint64_t)number * POSITION_PERIOD, raw,
				  ARRAY_SIZE(raw));
		telemetry_state_set(&heater_state, number, telemetry_integer(number));
		number += ARRAY_SIZE(raw);
		/* Move against the ticks, thus an interrupt comes at each place of the call. */
		k_busy_wait(next_random(60));
		if (++calls % 8 == 0) {
			k_usleep(300);
		}
	}
}

static void check(bool ok, const char *text)
{
	if (!ok && problem == NULL) {
		problem = text;
	}
}

/* The next expected time of each stream in this session, or 0 at its start */
static uint64_t next_adc;
static uint64_t next_position;

static void check_group(uint32_t group, uint64_t first, uint64_t end)
{
	uint64_t *next = group == group_index(&adc) ? &next_adc : &next_position;

	check(*next == 0 || *next == first, "samples are missing or double");
	*next = end;
}

static void read_session(void)
{
	static uint8_t buffer[CONFIG_TELEMETRY_MESSAGE_SIZE];
	bool first = true;
	int size;

	next_adc = 0;
	next_position = 0;
	while (true) {
		size = telemetry_read(&current, buffer, sizeof(buffer), K_FOREVER);
		if (size < 0) {
			check(size == -ENOTCONN, "wrong error");
			return;
		}
		check(cbor_decode_message(buffer, size, &message, NULL) == ZCBOR_SUCCESS,
		      "wrong message");
		check(first == (message.message_choice == message_hello_m_c), "wrong hello");
		first = false;
		messages++;
		if (message.message_choice == message_block_m_c) {
			const struct block *block = &message.message_block_m;
			size_t size = block->block_group == group_index(&adc) ? 8 : 4;

			check_group(block->block_group, block->block_at,
				    block->block_at +
					    block->block_data.len / size * block->block_period);
		} else if (message.message_choice == message_lost_m_c) {
			const struct lost *lost = &message.message_lost_m;

			losses++;
			if (lost->lost_group_choice == lost_group_uint_c) {
				uint32_t period = lost->lost_group_uint == group_index(&adc)
							  ? ADC_PERIOD
							  : POSITION_PERIOD;

				check(lost->lost_last - lost->lost_first ==
					      (uint64_t)(lost->lost_count - 1) * period,
				      "wrong number of lost samples");
				check_group(lost->lost_group_uint, lost->lost_first,
					    lost->lost_last + period);
			}
		}
		if (next_random(20) == 0) {
			k_usleep(next_random(20000));
		}
	}
}

static void read_sessions(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);
	while (!atomic_get(&stop) && problem == NULL) {
		if (telemetry_open(&current) == -EBUSY) {
			/* The other thread is still in telemetry_close(). */
			k_usleep(100);
			continue;
		}
		sessions++;
		read_session();
	}
}

ZTEST(telemetry, test_open_and_close_at_any_time)
{
	const int own = k_thread_priority_get(k_current_get());

	k_thread_priority_set(k_current_get(), K_PRIO_PREEMPT(5));
	atomic_clear(&stop);
	k_timer_init(&adc_timer, report_samples, NULL);
	k_timer_init(&event_timer, report_event, NULL);
	k_timer_start(&adc_timer, K_USEC(200), K_USEC(200));
	k_timer_start(&event_timer, K_USEC(700), K_USEC(700));
	k_thread_create(&source_thread, source_stack, K_THREAD_STACK_SIZEOF(source_stack),
			report_from_thread, NULL, NULL, NULL, K_PRIO_PREEMPT(3), 0, K_NO_WAIT);
	k_thread_create(&reader_thread, reader_stack, K_THREAD_STACK_SIZEOF(reader_stack),
			read_sessions, NULL, NULL, NULL, K_PRIO_PREEMPT(6), 0, K_NO_WAIT);
	while (sessions < SESSIONS && problem == NULL) {
		k_usleep(100 + next_random(30000));
		telemetry_close(&current);
		k_thread_priority_set(&reader_thread, K_PRIO_PREEMPT(4 + next_random(3)));
	}
	atomic_set(&stop, 1);
	do {
		telemetry_close(&current);
	} while (k_thread_join(&reader_thread, K_MSEC(5)) != 0);
	zassert_ok(k_thread_join(&source_thread, K_SECONDS(1)));
	k_timer_stop(&adc_timer);
	k_timer_stop(&event_timer);
	k_thread_priority_set(k_current_get(), own);
	TC_PRINT("%u sessions, %u messages, %u reports of a loss\n", sessions, messages, losses);
	zassert_is_null(problem, "%s", problem);
	zassert_true(messages > 10 * SESSIONS);
	zassert_true(losses > 0);

	/* No block got lost. */
	open_reader();
	for (int i = 0; i < CONFIG_TELEMETRY_BLOCK_COUNT; i++) {
		report_adc(i * ADC_BLOCK * ADC_PERIOD, i, ADC_BLOCK);
	}
	for (int i = 0; i < CONFIG_TELEMETRY_BLOCK_COUNT; i++) {
		expect_block(&adc, i * ADC_BLOCK * ADC_PERIOD, i, ADC_BLOCK);
	}
	expect_nothing();
}
