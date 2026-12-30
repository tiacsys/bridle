/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <math.h>

#include <bridle/boot_number.h>

#include "common.h"

static const struct event *find_state(const char *source)
{
	const struct hello *hello = &message.message_hello_m;

	for (size_t i = 0; i < hello->map_states_event_m_count; i++) {
		if (same(&hello->map_states_event_m[i].event_source, source)) {
			return &hello->map_states_event_m[i];
		}
	}
	zassert_unreachable("The state of %s is missing", source);

	return NULL;
}

static void read_hello(void)
{
	zassert_true(read_message(K_NO_WAIT) > 0);
	zassert_equal(message.message_choice, message_hello_m_c);
}

ZTEST(telemetry, test_hello_lists_the_channels)
{
	const struct hello *hello = &message.message_hello_m;
	uint64_t before = telemetry_now();
	const struct group_info *group;

	zassert_ok(telemetry_open(&reader));
	read_hello();
	zassert_true(same(&hello->map_device, "test device"));
	zassert_true(hello->map_boot_present);
	zassert_equal(hello->map_boot.map_boot, boot_number_get());
	zassert_between_inclusive(hello->map_now, before, telemetry_now());
	/* With the two polled groups of polled.c */
	zassert_equal(hello->map_groups_group_info_m_count, 5);

	group = &hello->map_groups_group_info_m[group_index(&adc)];
	zassert_true(same(&group->group_info_name, "adc"));
	zassert_equal(group->group_info_type_choice, group_info_type_i16_tstr_c);
	zassert_equal(group->group_info_period, ADC_PERIOD);
	zassert_equal(group->group_info_channels_channel_info_m_count, 4);
	zassert_true(
		same(&group->group_info_channels_channel_info_m[0].channel_info_name, "detector"));
	zassert_true(same(&group->group_info_channels_channel_info_m[0].channel_info_unit, "V"));
	zassert_equal(group->group_info_channels_channel_info_m[0].channel_info_scale, 0.5f);
	zassert_equal(group->group_info_channels_channel_info_m[0].channel_info_offset, -1.25f);

	group = &hello->map_groups_group_info_m[group_index(&temperature)];
	zassert_equal(group->group_info_type_choice, group_info_type_f32_tstr_c);
	zassert_equal(group->group_info_channels_channel_info_m_count, 3);
	zassert_true(same(&group->group_info_channels_channel_info_m[2].channel_info_unit, "°C"));

	group = &hello->map_groups_group_info_m[group_index(&position)];
	zassert_equal(group->group_info_type_choice, group_info_type_i32_tstr_c);
	zassert_equal(group->group_info_channels_channel_info_m_count, 1);
}

/* The name of this test makes it the first one: no other test has set a state yet. */
ZTEST(telemetry, test_a_state_without_a_value)
{
	const struct event *state;

	zassert_ok(telemetry_open(&reader));
	read_hello();
	zassert_equal(message.message_hello_m.map_states_event_m_count, 5);
	state = find_state("pump");
	zassert_true(same(&state->event_kind, "homed"));
	zassert_equal(state->event_at, 0);
	zassert_equal(state->event_value_choice, event_value_null_m_c);
}

ZTEST(telemetry, test_hello_has_the_last_states)
{
	const struct event *state;

	telemetry_state_set(&heater_state, 1000, telemetry_text("heating"));
	telemetry_state_set(&heater_state, 2000, telemetry_text("holding"));
	/* This is no change, so the time stays the same. */
	telemetry_state_set(&heater_state, 3000, telemetry_text("holding"));
	zassert_ok(telemetry_open(&reader));
	read_hello();
	state = find_state("heater");
	zassert_equal(state->event_at, 2000);
	zassert_equal(state->event_value_choice, event_value_tstr_c);
	zassert_true(same(&state->event_value_tstr, "holding"));
	expect_nothing();
}

ZTEST(telemetry, test_state_changes_are_events)
{
	open_reader();
	telemetry_state_set(&heater_state, 5000, telemetry_text("off"));
	telemetry_state_set(&heater_state, 6000, telemetry_text("off"));
	telemetry_state_set(&heater_state, 7000, telemetry_integer(1));
	telemetry_state_set(&heater_state, 8000, telemetry_boolean(true));
	expect_event(5000, "heater", "state");
	zassert_true(same(&message.message_event_m.event_value_tstr, "off"));
	expect_event(7000, "heater", "state");
	zassert_equal(message.message_event_m.event_value_choice, event_value_int_c);
	expect_event(8000, "heater", "state");
	zassert_equal(message.message_event_m.event_value_choice, event_value_bool_c);
	expect_nothing();
}

/* A change between telemetry_open() and the hello message arrives one time, not two times. */
ZTEST(telemetry, test_state_change_before_hello)
{
	telemetry_state_set(&heater_state, 1000, telemetry_text("off"));
	zassert_ok(telemetry_open(&reader));
	telemetry_state_set(&heater_state, 2000, telemetry_text("heating"));
	telemetry_event(3000, "test", "between", telemetry_null());
	read_hello();
	zassert_true(same(&find_state("heater")->event_value_tstr, "heating"));
	expect_event(3000, "test", "between");
	expect_nothing();
}

#define LONG_NAME(_letter) "a name with 32 bytes, state " _letter "..."

TELEMETRY_STATE_DEFINE(long_a, LONG_NAME("a"), LONG_NAME("A"));
TELEMETRY_STATE_DEFINE(long_b, LONG_NAME("b"), LONG_NAME("B"));
TELEMETRY_STATE_DEFINE(long_c, LONG_NAME("c"), LONG_NAME("C"));

/* If the states have long texts, hello has no space for all of them. The others follow. */
ZTEST(telemetry, test_states_that_do_not_fit_into_hello)
{
	static const struct telemetry_state *const states[] = {
		&heater_state, &pump_state, &long_a, &long_b, &long_c,
	};
	size_t in_hello;
	size_t after = 0;

	ARRAY_FOR_EACH(states, i) {
		telemetry_state_set(states[i], 1000 + i,
				    telemetry_text("0123456789 0123456789 0123456789"));
	}
	zassert_ok(telemetry_open(&reader));
	read_hello();
	zassert_true(message.message_hello_m.map_states_event_m_count < ARRAY_SIZE(states));
	in_hello = message.message_hello_m.map_states_event_m_count;

	/* A change before the state was sent: only the new value arrives. */
	ARRAY_FOR_EACH(states, i) {
		telemetry_state_set(states[i], 2000 + i, telemetry_integer(i));
	}
	telemetry_event(3000, "test", "last", telemetry_null());
	while (true) {
		zassert_true(read_message(K_NO_WAIT) > 0);
		zassert_equal(message.message_choice, message_event_m_c);
		if (message.message_event_m.event_at == 3000) {
			break;
		}
		zassert_equal(message.message_event_m.event_value_choice, event_value_int_c);
		after++;
	}
	/* Each state arrives one time: as a change, or because it did not fit into hello. */
	zassert_true(in_hello > 0);
	zassert_equal(after, ARRAY_SIZE(states));
	expect_nothing();

	ARRAY_FOR_EACH(states, i) {
		telemetry_state_set(states[i], 0, telemetry_null());
	}
}

/* NaN is not equal to itself, but it is no change. */
ZTEST(telemetry, test_state_that_is_not_a_number)
{
	open_reader();
	telemetry_state_set(&heater_state, 1, telemetry_real(NAN));
	telemetry_state_set(&heater_state, 2, telemetry_real(NAN));
	telemetry_state_set(&heater_state, 3, telemetry_real(1.0f));
	expect_event(1, "heater", "state");
	expect_event(3, "heater", "state");
	expect_nothing();
}
