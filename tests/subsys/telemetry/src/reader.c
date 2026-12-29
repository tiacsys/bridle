/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include "common.h"

static K_THREAD_STACK_DEFINE(stack, 2048);
static struct k_thread thread;
static uint8_t thread_buffer[CONFIG_TELEMETRY_MESSAGE_SIZE];
static struct telemetry_reader thread_reader;
static int thread_result;

static K_THREAD_STACK_DEFINE(closer_stack, 1024);
static struct k_thread closer;

static void read_forever(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	do {
		thread_result = telemetry_read(&thread_reader, thread_buffer, sizeof(thread_buffer),
					       K_FOREVER);
	} while (thread_result > 0);
}

static void close_reader(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	telemetry_close(&thread_reader);
}

static void start_thread(int priority)
{
	k_thread_create(&thread, stack, K_THREAD_STACK_SIZEOF(stack), read_forever, NULL, NULL,
			NULL, priority, 0, K_NO_WAIT);
}

ZTEST(telemetry, test_one_reader)
{
	struct telemetry_reader second = {0};
	static uint8_t buffer[CONFIG_TELEMETRY_MESSAGE_SIZE];

	open_reader();
	zassert_equal(telemetry_open(&second), -EBUSY);
	/* A refused reader cannot disturb the first one. */
	zassert_equal(telemetry_read(&second, buffer, sizeof(buffer), K_NO_WAIT), -ENOTCONN);
	telemetry_close(&second);
	telemetry_event(1, "test", "event", telemetry_null());
	expect_event(1, "test", "event");

	telemetry_close(&reader);
	zassert_ok(telemetry_open(&second));
	zassert_equal(read_message(K_FOREVER), -ENOTCONN);
	telemetry_close(&reader);
	zassert_true(telemetry_read(&second, buffer, sizeof(buffer), K_NO_WAIT) > 0);
	telemetry_close(&second);
}

ZTEST(telemetry, test_small_buffer)
{
	static uint8_t buffer[CONFIG_TELEMETRY_MESSAGE_SIZE - 1];

	zassert_ok(telemetry_open(&reader));
	zassert_equal(telemetry_read(&reader, buffer, sizeof(buffer), K_NO_WAIT), -EINVAL);
	/* No message is lost. */
	zassert_true(read_message(K_NO_WAIT) > 0);
	zassert_equal(message.message_choice, message_hello_m_c);
}

/* Without a reader, the service keeps nothing. A new reader gets nothing from before. */
ZTEST(telemetry, test_new_reader_starts_empty)
{
	report_adc(0, 0, 3);
	telemetry_event(1, "test", "old", telemetry_null());
	open_reader();
	expect_nothing();

	/* The first reader leaves all kinds of data: full and open blocks, and losses. */
	for (int i = 0; i < 2 * CONFIG_TELEMETRY_BLOCK_COUNT; i++) {
		report_adc(i * ADC_BLOCK * ADC_PERIOD, i, ADC_BLOCK);
		telemetry_event(i, "test", "old", telemetry_null());
	}
	(void)read_message(K_NO_WAIT);
	report_adc(0, 0, 1);
	telemetry_state_set(&pump_state, k_uptime_get(), telemetry_integer(k_uptime_get()));
	telemetry_close(&reader);

	open_reader();
	expect_nothing();
	/* All blocks are free again. */
	for (int i = 0; i < CONFIG_TELEMETRY_BLOCK_COUNT; i++) {
		report_adc(i * ADC_BLOCK * ADC_PERIOD, i, ADC_BLOCK);
	}
	for (int i = 0; i < CONFIG_TELEMETRY_BLOCK_COUNT; i++) {
		expect_block(&adc, i * ADC_BLOCK * ADC_PERIOD, i, ADC_BLOCK);
	}
	expect_nothing();
}

/* telemetry_close() ends a wait in another thread, for each order of the priorities. */
ZTEST(telemetry, test_close_ends_the_wait)
{
	const int own = k_thread_priority_get(k_current_get());

	for (int priority = own - 1; priority <= own + 1; priority++) {
		zassert_ok(telemetry_open(&thread_reader));
		start_thread(priority);
		k_msleep(10);
		zassert_equal(k_thread_join(&thread, K_NO_WAIT), -EBUSY);
		telemetry_close(&thread_reader);
		/* The next reader can start at once. */
		open_reader();
		zassert_ok(k_thread_join(&thread, K_MSEC(10)));
		zassert_equal(thread_result, -ENOTCONN);
		telemetry_close(&reader);
	}
}

ZTEST(telemetry, test_two_threads_with_one_reader)
{
	zassert_ok(telemetry_open(&thread_reader));
	start_thread(K_PRIO_PREEMPT(0));
	k_msleep(10);
	zassert_equal(
		telemetry_read(&thread_reader, thread_buffer, sizeof(thread_buffer), K_NO_WAIT),
		-EBUSY);
	telemetry_close(&thread_reader);
	zassert_ok(k_thread_join(&thread, K_MSEC(10)));
}

/* A reader that waits gets an event at once. */
ZTEST(telemetry, test_event_ends_the_wait)
{
	zassert_ok(telemetry_open(&thread_reader));
	start_thread(k_thread_priority_get(k_current_get()) - 1);
	k_msleep(10);
	thread_result = 0;
	telemetry_event(1, "test", "event", telemetry_null());
	k_yield();
	zassert_true(thread_result > 0);
	telemetry_close(&thread_reader);
	zassert_ok(k_thread_join(&thread, K_MSEC(10)));
	zassert_equal(thread_result, -ENOTCONN);
}

/* An aborted thread breaks the rule, but the next reader must be able to start. */
ZTEST(telemetry, test_close_after_an_abort)
{
	zassert_ok(telemetry_open(&thread_reader));
	start_thread(K_PRIO_PREEMPT(0));
	k_msleep(10);
	k_thread_abort(&thread);

	/* Another thread closes, thus a close that hangs does not stop the test. */
	k_thread_create(&closer, closer_stack, K_THREAD_STACK_SIZEOF(closer_stack), close_reader,
			NULL, NULL, NULL, K_PRIO_PREEMPT(0), 0, K_NO_WAIT);
	zassert_ok(k_thread_join(&closer, K_SECONDS(1)), "telemetry_close() hangs");
	open_reader();
}

/* The abort comes at any place in telemetry_read(). No block gets lost. */
ZTEST(telemetry, test_abort_at_any_time)
{
	const int own = k_thread_priority_get(k_current_get());
	uint64_t at = 0;

	k_thread_priority_set(k_current_get(), K_PRIO_PREEMPT(1));
	for (int i = 0; i < 300; i++) {
		zassert_ok(telemetry_open(&thread_reader));
		for (int j = 0; j < CONFIG_TELEMETRY_BLOCK_COUNT; j++) {
			report_adc(at, j, ADC_BLOCK);
			at += ADC_BLOCK * ADC_PERIOD;
		}
		start_thread(K_PRIO_PREEMPT(2));
		/* Move against the ticks, or the abort always comes at the same place. */
		k_busy_wait(i % 97);
		k_usleep(100 * (1 + i % 31));
		k_thread_abort(&thread);
		telemetry_close(&thread_reader);
	}
	k_thread_priority_set(k_current_get(), own);

	open_reader();
	for (int i = 0; i < CONFIG_TELEMETRY_BLOCK_COUNT; i++) {
		report_adc(i * ADC_BLOCK * ADC_PERIOD, i, ADC_BLOCK);
	}
	for (int i = 0; i < CONFIG_TELEMETRY_BLOCK_COUNT; i++) {
		expect_block(&adc, i * ADC_BLOCK * ADC_PERIOD, i, ADC_BLOCK);
	}
	expect_nothing();
}

/* The second close waits too, until the first reader left telemetry_read(). */
ZTEST(telemetry, test_two_threads_close)
{
	const int own = k_thread_priority_get(k_current_get());

	k_thread_priority_set(k_current_get(), K_PRIO_PREEMPT(2));
	zassert_ok(telemetry_open(&thread_reader));
	start_thread(K_PRIO_PREEMPT(3));
	k_msleep(10);
	/* The closer waits for the reader, which cannot run before this thread waits. */
	k_thread_create(&closer, closer_stack, K_THREAD_STACK_SIZEOF(closer_stack), close_reader,
			NULL, NULL, NULL, K_PRIO_PREEMPT(1), 0, K_NO_WAIT);
	zassert_equal(k_thread_join(&closer, K_NO_WAIT), -EBUSY);
	telemetry_close(&thread_reader);
	zassert_ok(telemetry_open(&reader), "the first close is not complete");
	k_thread_priority_set(k_current_get(), own);
	zassert_ok(k_thread_join(&thread, K_SECONDS(1)));
	zassert_ok(k_thread_join(&closer, K_SECONDS(1)));
}

static void close_and_open(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	telemetry_close(&thread_reader);
	zassert_ok(telemetry_open(&thread_reader));
}

/* The first close is complete, and its thread opens the same reader again. */
ZTEST(telemetry, test_second_close_keeps_the_next_session)
{
	const int own = k_thread_priority_get(k_current_get());

	k_thread_priority_set(k_current_get(), K_PRIO_PREEMPT(2));
	zassert_ok(telemetry_open(&thread_reader));
	start_thread(K_PRIO_PREEMPT(3));
	k_msleep(10);
	k_thread_create(&closer, closer_stack, K_THREAD_STACK_SIZEOF(closer_stack), close_and_open,
			NULL, NULL, NULL, K_PRIO_PREEMPT(1), 0, K_NO_WAIT);
	zassert_equal(k_thread_join(&closer, K_NO_WAIT), -EBUSY);
	telemetry_close(&thread_reader);
	k_thread_priority_set(k_current_get(), own);
	zassert_ok(k_thread_join(&thread, K_SECONDS(1)));
	zassert_ok(k_thread_join(&closer, K_SECONDS(1)));

	/* The new session is still open, and hello is its first message. */
	zassert_true(telemetry_read(&thread_reader, thread_buffer, sizeof(thread_buffer),
				    K_NO_WAIT) > 0);
	telemetry_close(&thread_reader);
}
