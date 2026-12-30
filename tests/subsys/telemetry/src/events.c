/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include "common.h"

ZTEST(telemetry, test_event_values)
{
	const struct event *event = &message.message_event_m;

	open_reader();
	telemetry_event(1, "script", "print", telemetry_text("volume 5 µl"));
	telemetry_event(2, "script", "start", telemetry_integer(-3000000000LL));
	telemetry_event(3, "script", "level", telemetry_real(0.25f));
	telemetry_event(4, "script", "ready", telemetry_boolean(true));
	telemetry_event(5, "script", "end", telemetry_null());
	telemetry_event(6, "script", "print", telemetry_text(""));

	expect_event(1, "script", "print");
	zassert_equal(event->event_value_choice, event_value_tstr_c);
	zassert_true(same(&event->event_value_tstr, "volume 5 µl"));
	expect_event(2, "script", "start");
	zassert_equal(event->event_value_choice, event_value_int_c);
	zassert_equal(event->event_value_int, -3000000000LL);
	expect_event(3, "script", "level");
	zassert_equal(event->event_value_choice, event_value_float32_c);
	zassert_equal(event->event_value_float32, 0.25f);
	expect_event(4, "script", "ready");
	zassert_equal(event->event_value_choice, event_value_bool_c);
	zassert_true(event->event_value_bool);
	expect_event(5, "script", "end");
	zassert_equal(event->event_value_choice, event_value_null_m_c);
	expect_event(6, "script", "print");
	zassert_equal(event->event_value_choice, event_value_tstr_c);
	zassert_equal(event->event_value_tstr.len, 0);
	expect_nothing();
}

/* The service copies the texts, and a text can be in a buffer that changes. */
ZTEST(telemetry, test_event_copies_the_texts)
{
	char source[] = "one";
	char text[] = "two";

	open_reader();
	telemetry_event(1, source, "print", telemetry_text(text));
	memset(source, 'x', sizeof(source) - 1);
	memset(text, 'x', sizeof(text) - 1);
	expect_event(1, "one", "print");
	zassert_true(same(&message.message_event_m.event_value_tstr, "two"));
}

/* A text in a message is always UTF-8, or a browser can refuse the message. */
ZTEST(telemetry, test_long_and_wrong_texts)
{
	static const struct {
		const char *text;
		const char *expected;
	} cases[] = {
		{"0123456789012345678901234567890123456789", "01234567890123456789012345678901"},
		/* The limit is in the middle of a character. */
		{"0123456789012345678901234567890°C", "0123456789012345678901234567890"},
		{"012345678901234567890123456789\xe2\x82\xac", "012345678901234567890123456789"},
		{"012345678901234567890123456789°C", "012345678901234567890123456789°"},
		{"a\xffz\x80z", "a?z?z"},
		/* Too long forms, half of a surrogate pair, and a too large number */
		{"\xc0\xaf", "??"},
		{"\xe0\x80\xaf", "???"},
		{"\xed\xa0\x80", "???"},
		{"\xf4\x90\x80\x80", "????"},
		{"\xe2\x82x", "??x"},
		{"€ 😀", "€ 😀"},
	};

	open_reader();
	ARRAY_FOR_EACH_PTR(cases, test) {
		const struct zcbor_string *value = &message.message_event_m.event_value_tstr;

		telemetry_event(1, "test", "text", telemetry_text(test->text));
		expect_event(1, "test", "text");
		zassert_true(same(value, test->expected), "\"%.*s\" is not \"%s\"", (int)value->len,
			     (const char *)value->value, test->expected);
	}
}

ZTEST(telemetry, test_lost_events)
{
	uint64_t kept = 0;
	int size;

	open_reader();
	for (int i = 1; i <= 100; i++) {
		telemetry_event(i, "test", "number", telemetry_integer(i));
	}
	while (true) {
		size = read_message(K_NO_WAIT);
		zassert_true(size > 0);
		if (message.message_choice != message_event_m_c) {
			break;
		}
		kept++;
		zassert_equal(message.message_event_m.event_at, kept);
		zassert_equal(message.message_event_m.event_value_int, kept);
	}
	zassert_between_inclusive(kept, 5, 99);
	zassert_equal(message.message_choice, message_lost_m_c);
	zassert_equal(message.message_lost_m.lost_group_choice, lost_group_null_m_c);
	zassert_equal(message.message_lost_m.lost_first, kept + 1);
	zassert_equal(message.message_lost_m.lost_last, 100);
	zassert_equal(message.message_lost_m.lost_count, 100 - kept);

	/* New events arrive again. */
	telemetry_event(200, "test", "number", telemetry_integer(200));
	expect_event(200, "test", "number");
	expect_nothing();
}

/* The report of the loss comes between the events before and after it. */
ZTEST(telemetry, test_lost_events_in_the_middle)
{
	int last = 0;
	bool lost = false;

	open_reader();
	for (int i = 1; i <= 100; i++) {
		telemetry_event(i, "test", "number", telemetry_integer(i));
	}
	for (int i = 1; i <= 4; i++) {
		expect_event(i, "test", "number");
	}
	telemetry_event(101, "test", "number", telemetry_integer(101));
	while (last != 101) {
		zassert_true(read_message(K_NO_WAIT) > 0);
		if (message.message_choice == message_lost_m_c) {
			zassert_equal(message.message_lost_m.lost_first, last + 1);
			zassert_equal(message.message_lost_m.lost_last, 100);
			lost = true;
			continue;
		}
		last = message.message_event_m.event_value_int;
		zassert_equal(lost, last == 101);
	}
	expect_nothing();
}

static void flood(int first, int count)
{
	for (int i = 0; i < count; i++) {
		telemetry_event(first + i, "test", "number", telemetry_integer(first + i));
	}
}

/* Many events do not push out the changes of a state. */
ZTEST(telemetry, test_state_changes_during_many_events)
{
	const struct event *event = &message.message_event_m;
	uint32_t changes = 0;
	uint64_t last = 0;

	telemetry_state_set(&heater_state, 0, telemetry_null());
	open_reader();
	flood(1, 300);
	telemetry_state_set(&heater_state, 301, telemetry_text("heating"));
	flood(302, 500);
	telemetry_state_set(&heater_state, 802, telemetry_null());
	flood(803, 100);

	while (read_message(K_NO_WAIT) > 0) {
		if (message.message_choice == message_lost_m_c) {
			/* The report is between the events before and after it. */
			zassert_true(message.message_lost_m.lost_first > last);
			last = message.message_lost_m.lost_last;
			continue;
		}
		zassert_equal(message.message_choice, message_event_m_c);
		zassert_true(event->event_at > last);
		last = event->event_at;
		if (same(&event->event_source, "heater")) {
			zassert_equal(event->event_at, changes == 0 ? 301 : 802);
			zassert_equal(event->event_value_choice,
				      changes == 0 ? event_value_tstr_c : event_value_null_m_c);
			changes++;
		}
	}
	zassert_equal(changes, 2, "%u changes", changes);
	zassert_equal(last, 902);
}

static void flood_rare(int first, int count)
{
	for (int i = 0; i < count; i++) {
		telemetry_event_rare(first + i, "test", "rare", telemetry_integer(first + i));
	}
}

/* Count the changes of the state of the heater that the reader still gets. */
static int read_changes(void)
{
	int changes = 0;

	while (read_message(K_NO_WAIT) > 0) {
		if (message.message_choice == message_event_m_c &&
		    same(&message.message_event_m.event_source, "heater")) {
			changes++;
		}
	}

	return changes;
}

/* Rare events have more space than others, but they do not hide the states. */
ZTEST(telemetry, test_state_changes_during_many_rare_events)
{
	telemetry_state_set(&heater_state, 0, telemetry_null());
	open_reader();
	flood_rare(1, 300);
	telemetry_state_set(&heater_state, 301, telemetry_text("heating"));
	flood_rare(302, 500);
	telemetry_state_set(&heater_state, 802, telemetry_null());
	zassert_equal(read_changes(), 2);
}

/* Some short runs with some rare events each, and the reader does not read in between. */
ZTEST(telemetry, test_states_of_runs_with_rare_events)
{
	telemetry_state_set(&heater_state, 0, telemetry_null());
	open_reader();
	for (int run = 1; run <= 6; run++) {
		telemetry_state_set(&heater_state, 100 * run, telemetry_integer(run));
		flood_rare(100 * run + 1, 16);
	}
	zassert_equal(read_changes(), 6);
}

/* If the change of a state is lost, the reader gets the last value later. */
ZTEST(telemetry, test_lost_state)
{
	telemetry_state_set(&heater_state, 1, telemetry_text("off"));
	open_reader();
	/* Only changes of states can fill the last part of the buffer. */
	for (int i = 1; i <= 100; i++) {
		telemetry_state_set(&pump_state, i, telemetry_integer(i));
	}
	telemetry_state_set(&heater_state, 101, telemetry_text("heating"));
	telemetry_state_set(&heater_state, 102, telemetry_text("holding"));
	do {
		zassert_true(read_message(K_NO_WAIT) > 0);
	} while (message.message_choice == message_event_m_c);
	zassert_equal(message.message_choice, message_lost_m_c);
	zassert_equal(message.message_lost_m.lost_last, 102);
	expect_event(102, "heater", "state");
	zassert_true(same(&message.message_event_m.event_value_tstr, "holding"));
	expect_event(100, "pump", "homed");
	expect_nothing();
	telemetry_state_set(&pump_state, 0, telemetry_null());
}
