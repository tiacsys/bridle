/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include "common.h"

/* More than 32 bits, as after 71 minutes */
#define START (5ULL * UINT32_MAX)

ZTEST(telemetry, test_full_block)
{
	open_reader();
	for (int i = 0; i < ADC_BLOCK; i++) {
		report_adc(START + i * ADC_PERIOD, i, 1);
	}
	/* A full block needs no wait. */
	zassert_true(read_message(K_NO_WAIT) > 0);
	zassert_equal(message.message_choice, message_block_m_c);
	zassert_equal(message.message_block_m.block_at, START);
	expect_nothing();
}

ZTEST(telemetry, test_block_that_is_not_full)
{
	int64_t before = k_uptime_get();

	open_reader();
	report_adc(START, 7, 3);
	zassert_equal(read_message(K_NO_WAIT), -EAGAIN);
	expect_block(&adc, START, 7, 3);
	zassert_within(k_uptime_get() - before, CONFIG_TELEMETRY_BLOCK_TIME_MS, 20);
	/* The next sample starts a new block. */
	report_adc(START + 3 * ADC_PERIOD, 10, 1);
	expect_block(&adc, START + 3 * ADC_PERIOD, 10, 1);
}

ZTEST(telemetry, test_many_samples_at_once)
{
	const size_t count = 2 * ADC_BLOCK;

	open_reader();
	report_adc(START, 0, 3);
	report_adc(START + 3 * ADC_PERIOD, 3, count);
	expect_block(&adc, START, 0, ADC_BLOCK);
	expect_block(&adc, START + ADC_BLOCK * ADC_PERIOD, ADC_BLOCK, ADC_BLOCK);
	expect_block(&adc, START + count * ADC_PERIOD, count, 3);
}

ZTEST(telemetry, test_gap_starts_a_block)
{
	const uint64_t limit = CONFIG_TELEMETRY_TOLERANCE_US;
	uint64_t at = START;

	open_reader();
	report_adc(at, 0, 1);
	/* Within the tolerance */
	report_adc(at + ADC_PERIOD + limit, 1, 1);
	report_adc(at + 2 * ADC_PERIOD - limit, 2, 1);
	/* Too late */
	at += 3 * ADC_PERIOD + limit + 1;
	report_adc(at, 3, 1);
	/* The new block has a new time, thus this one is on time. */
	report_adc(at + ADC_PERIOD, 4, 1);
	/* One sample is missing. */
	report_adc(at + 3 * ADC_PERIOD, 6, 1);
	/* Too early */
	report_adc(at + 4 * ADC_PERIOD - limit - 1, 7, 1);
	expect_block(&adc, START, 0, 3);
	expect_block(&adc, at, 3, 2);
	expect_block(&adc, at + 3 * ADC_PERIOD, 6, 1);
	expect_block(&adc, at + 4 * ADC_PERIOD - limit - 1, 7, 1);
}

ZTEST(telemetry, test_types)
{
	const float degrees[] = {36.5f, -40.0f, 21.25f};
	const int32_t steps = -100000;
	float decoded[3];
	int32_t value;

	open_reader();
	telemetry_samples(&temperature, START, degrees, 1);
	telemetry_samples(&position, START, &steps, 1);
	for (int i = 0; i < 2; i++) {
		zassert_true(read_message(K_SECONDS(1)) > 0);
		zassert_equal(message.message_choice, message_block_m_c);
		if (message.message_block_m.block_group == group_index(&temperature)) {
			zassert_equal(message.message_block_m.block_data.len, sizeof(decoded));
			memcpy(decoded, message.message_block_m.block_data.value, sizeof(decoded));
			zassert_mem_equal(decoded, degrees, sizeof(degrees));
		} else {
			zassert_equal(message.message_block_m.block_data.len, sizeof(value));
			memcpy(&value, message.message_block_m.block_data.value, sizeof(value));
			zassert_equal(value, steps);
		}
	}
	expect_nothing();
}

/* The reader stops, and the sources continue. The reader gets the number of lost samples at the
 * correct place.
 */
ZTEST(telemetry, test_lost_samples)
{
	const size_t kept = CONFIG_TELEMETRY_BLOCK_COUNT * ADC_BLOCK;
	size_t next = 0;

	open_reader();
	while (next < kept + 5) {
		report_adc(START + next * ADC_PERIOD, next, 1);
		next++;
	}
	expect_block(&adc, START, 0, ADC_BLOCK);
	/* There is a free block again. */
	report_adc(START + next * ADC_PERIOD, next, 1);
	for (size_t first = ADC_BLOCK; first < kept; first += ADC_BLOCK) {
		expect_block(&adc, START + first * ADC_PERIOD, first, ADC_BLOCK);
	}
	k_msleep(CONFIG_TELEMETRY_BLOCK_TIME_MS + 1);
	expect_lost(&adc, START + kept * ADC_PERIOD, START + (next - 1) * ADC_PERIOD, 5);
	expect_block(&adc, START + next * ADC_PERIOD, next, 1);
	expect_nothing();
}

/* The source ends in the gap, so there is no later block. */
ZTEST(telemetry, test_lost_samples_at_the_end)
{
	const size_t kept = CONFIG_TELEMETRY_BLOCK_COUNT * ADC_BLOCK;

	open_reader();
	for (size_t first = 0; first < kept; first += ADC_BLOCK) {
		report_adc(START + first * ADC_PERIOD, first, ADC_BLOCK);
	}
	report_adc(START + kept * ADC_PERIOD, kept, 3);
	for (size_t first = 0; first < kept; first += ADC_BLOCK) {
		expect_block(&adc, START + first * ADC_PERIOD, first, ADC_BLOCK);
	}
	expect_lost(&adc, START + kept * ADC_PERIOD, START + (kept + 2) * ADC_PERIOD, 3);
	expect_nothing();
}
