/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include "common.h"

TELEMETRY_GROUP_DEFINE(temperature, "temperature", TELEMETRY_F32, TEMPERATURE_PERIOD,
		       TELEMETRY_CHANNEL("block", "°C", 1.0f, 0.0f),
		       TELEMETRY_CHANNEL("chamber", "°C", 1.0f, 0.0f),
		       TELEMETRY_CHANNEL("ambient", "°C", 1.0f, 0.0f));
TELEMETRY_GROUP_DEFINE(position, "position", TELEMETRY_I32, POSITION_PERIOD,
		       TELEMETRY_CHANNEL("steps", "", 1.0f, 0.0f));
TELEMETRY_GROUP_DEFINE(adc, "adc", TELEMETRY_I16, ADC_PERIOD,
		       TELEMETRY_CHANNEL("detector", "V", 0.5f, -1.25f),
		       TELEMETRY_CHANNEL("signal", "V", 0.001f, 0.0f),
		       TELEMETRY_CHANNEL("pressure", "bar", 0.001f, 0.0f),
		       TELEMETRY_CHANNEL("supply", "V", 0.001f, 0.0f));

TELEMETRY_STATE_DEFINE(heater_state, "heater", "state");
TELEMETRY_STATE_DEFINE(pump_state, "pump", "homed");

struct telemetry_reader reader;
struct message_r message;

static uint8_t buffer[CONFIG_TELEMETRY_MESSAGE_SIZE];

uint32_t group_index(const struct telemetry_group *group)
{
	uint32_t index = 0;

	STRUCT_SECTION_FOREACH(telemetry_group, other) {
		if (other == group) {
			break;
		}
		index++;
	}

	return index;
}

void report_adc(uint64_t at, int first, size_t count)
{
	struct adc_sample samples[2 * ADC_BLOCK];

	zassert_true(count <= ARRAY_SIZE(samples));
	for (size_t i = 0; i < count; i++) {
		ARRAY_FOR_EACH(samples[i].raw, channel) {
			samples[i].raw[channel] = first + i;
		}
	}
	telemetry_samples(&adc, at, samples, count);
}

int read_message(k_timeout_t timeout)
{
	int size = telemetry_read(&reader, buffer, sizeof(buffer), timeout);
	size_t used = 0;

	if (size > 0) {
		zassert_ok(cbor_decode_message(buffer, size, &message, &used),
			   "A message does not match the schema");
		zassert_equal(used, size);
	}

	return size;
}

void open_reader(void)
{
	zassert_ok(telemetry_open(&reader));
	zassert_true(read_message(K_NO_WAIT) > 0);
	zassert_equal(message.message_choice, message_hello_m_c);
}

void expect_block(const struct telemetry_group *group, uint64_t at, int first, size_t count)
{
	const struct block *block = &message.message_block_m;
	size_t values = count * group->channel_count;

	/* A block that is not full needs some time. */
	zassert_true(read_message(K_MSEC(CONFIG_TELEMETRY_BLOCK_TIME_MS + 10)) > 0);
	zassert_equal(message.message_choice, message_block_m_c);
	zassert_equal(block->block_group, group_index(group));
	zassert_equal(block->block_at, at);
	zassert_equal(block->block_period, group->period_us);
	zassert_equal(block->block_encoding, 0);
	zassert_equal(block->block_data.len, values * TELEMETRY_TYPE_SIZE(group->type));
	if (group->type != TELEMETRY_I16) {
		return;
	}
	for (size_t i = 0; i < values; i++) {
		const uint8_t *raw = &block->block_data.value[i * sizeof(int16_t)];

		zassert_equal((int16_t)(raw[0] | (raw[1] << 8)),
			      first + (int)(i / group->channel_count));
	}
}

void expect_event(uint64_t at, const char *source, const char *kind)
{
	const struct event *event = &message.message_event_m;

	zassert_true(read_message(K_NO_WAIT) > 0);
	zassert_equal(message.message_choice, message_event_m_c);
	zassert_equal(event->event_at, at);
	zassert_true(same(&event->event_source, source));
	zassert_true(same(&event->event_kind, kind));
}

void expect_lost(const struct telemetry_group *group, uint64_t first, uint64_t last, uint32_t count)
{
	const struct lost *lost = &message.message_lost_m;

	zassert_true(read_message(K_NO_WAIT) > 0);
	zassert_equal(message.message_choice, message_lost_m_c);
	if (group == NULL) {
		zassert_equal(lost->lost_group_choice, lost_group_null_m_c);
	} else {
		zassert_equal(lost->lost_group_choice, lost_group_uint_c);
		zassert_equal(lost->lost_group_uint, group_index(group));
	}
	zassert_equal(lost->lost_first, first);
	zassert_equal(lost->lost_last, last);
	zassert_equal(lost->lost_count, count, "%u lost, not %u", (uint32_t)lost->lost_count,
		      count);
}

void expect_nothing(void)
{
	zassert_equal(read_message(K_MSEC(2 * CONFIG_TELEMETRY_BLOCK_TIME_MS)), -EAGAIN);
}

bool same(const struct zcbor_string *string, const char *text)
{
	return string->len == strlen(text) && memcmp(string->value, text, string->len) == 0;
}

static void close_reader(void *fixture)
{
	ARG_UNUSED(fixture);

	telemetry_close(&reader);
	polled_off();
}

ZTEST_SUITE(telemetry, NULL, NULL, NULL, close_reader, NULL);
