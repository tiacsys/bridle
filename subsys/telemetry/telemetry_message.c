/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* For strnlen() */
#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

#include <zcbor_common.h>
#include <zcbor_encode.h>

#include <bridle/boot_number.h>

#include "telemetry_message.h"

/* The first number of a message, see telemetry.cddl */
enum {
	MESSAGE_HELLO,
	MESSAGE_BLOCK,
	MESSAGE_EVENT,
	MESSAGE_LOST,
};

#define PROTOCOL_VERSION 1
#define ENCODING_RAW     0

/* The deepest value is a channel: message, map, groups, group, channels, channel. */
#define HELLO_DEPTH 6

/* zcbor needs the largest number of items only for canonical CBOR. */
#define HELLO_ITEMS  2
#define HELLO_KEYS   6
#define GROUP_KEYS   4
#define CHANNEL_KEYS 4
#define BLOCK_ITEMS  6
#define EVENT_ITEMS  5
#define LOST_ITEMS   5

static bool put_text(zcbor_state_t *state, const char *text)
{
	return zcbor_tstr_encode_ptr(state, text, strlen(text));
}

/* Return the size of the character at the start of the text, or 0 if it is not UTF-8. */
static size_t character_size(const uint8_t *text, size_t length, bool *incomplete)
{
	uint8_t low = 0x80;
	uint8_t high = 0xbf;
	size_t size;

	if (text[0] < 0x80) {
		return 1;
	} else if (IN_RANGE(text[0], 0xc2, 0xdf)) {
		size = 2;
	} else if (IN_RANGE(text[0], 0xe0, 0xef)) {
		size = 3;
		/* No forms that are too long, and no surrogates */
		low = text[0] == 0xe0 ? 0xa0 : low;
		high = text[0] == 0xed ? 0x9f : high;
	} else if (IN_RANGE(text[0], 0xf0, 0xf4)) {
		size = 4;
		/* No forms that are too long, and nothing above U+10FFFF */
		low = text[0] == 0xf0 ? 0x90 : low;
		high = text[0] == 0xf4 ? 0x8f : high;
	} else {
		return 0;
	}

	for (size_t i = 1; i < size; i++) {
		if (i == length) {
			*incomplete = true;
			return 0;
		}
		if (!IN_RANGE(text[i], low, high)) {
			return 0;
		}
		low = 0x80;
		high = 0xbf;
	}

	return size;
}

/* CBOR allows only UTF-8 in a text. Replace each other byte, and remove an incomplete character
 * at the end, because the text can be cut there.
 */
static bool put_clean_text(zcbor_state_t *state, char *text, size_t length)
{
	size_t i = 0;

	while (i < length) {
		bool incomplete = false;
		size_t size = character_size((const uint8_t *)&text[i], length - i, &incomplete);

		if (incomplete) {
			length = i;
		} else if (size == 0) {
			text[i++] = '?';
		} else {
			i += size;
		}
	}

	return zcbor_tstr_encode_ptr(state, text, length);
}

static bool put_value(zcbor_state_t *state, struct telemetry_event_copy *event)
{
	switch (event->value.type) {
	case TELEMETRY_VALUE_TEXT:
		return put_clean_text(state, event->text, event->text_length);
	case TELEMETRY_VALUE_INTEGER:
		return zcbor_int64_put(state, event->value.integer);
	case TELEMETRY_VALUE_REAL:
		return zcbor_float32_put(state, event->value.real);
	case TELEMETRY_VALUE_BOOLEAN:
		return zcbor_bool_put(state, event->value.boolean);
	default:
		return zcbor_nil_put(state, NULL);
	}
}

static bool put_event(zcbor_state_t *state, struct telemetry_event_copy *event)
{
	return zcbor_list_start_encode(state, EVENT_ITEMS) &&
	       zcbor_uint32_put(state, MESSAGE_EVENT) && zcbor_uint64_put(state, event->at) &&
	       put_clean_text(state, event->source, event->source_length) &&
	       put_clean_text(state, event->kind, event->kind_length) && put_value(state, event) &&
	       zcbor_list_end_encode(state, EVENT_ITEMS);
}

static bool put_channel(zcbor_state_t *state, const struct telemetry_channel *channel)
{
	return zcbor_map_start_encode(state, CHANNEL_KEYS) && put_text(state, "name") &&
	       put_text(state, channel->name) && put_text(state, "unit") &&
	       put_text(state, channel->unit) && put_text(state, "scale") &&
	       zcbor_float32_put(state, channel->scale) && put_text(state, "offset") &&
	       zcbor_float32_put(state, channel->offset) &&
	       zcbor_map_end_encode(state, CHANNEL_KEYS);
}

static bool put_group(zcbor_state_t *state, const struct telemetry_group *group)
{
	static const char *const types[] = {
		[TELEMETRY_I16] = "i16",
		[TELEMETRY_I32] = "i32",
		[TELEMETRY_F32] = "f32",
	};
	bool ok = zcbor_map_start_encode(state, GROUP_KEYS) && put_text(state, "name") &&
		  put_text(state, group->name) && put_text(state, "type") &&
		  put_text(state, types[group->type]) && put_text(state, "period") &&
		  zcbor_uint32_put(state, group->period_us) && put_text(state, "channels") &&
		  zcbor_list_start_encode(state, group->channel_count);

	for (size_t i = 0; ok && i < group->channel_count; i++) {
		ok = put_channel(state, &group->channels[i]);
	}

	return ok && zcbor_list_end_encode(state, group->channel_count) &&
	       zcbor_map_end_encode(state, GROUP_KEYS);
}

static uint32_t group_index(const struct telemetry_group *group)
{
	STRUCT_SECTION_START_EXTERN(telemetry_group);

	return group - STRUCT_SECTION_START(telemetry_group);
}

static int message_size(const zcbor_state_t *state, const uint8_t *buffer, bool ok)
{
	return ok ? (int)(state->payload - buffer) : -EMSGSIZE;
}

/* The largest sizes of the parts of a message in CBOR */
#define SIZE_LIST  4 /* The start with a number of items, and the end */
#define SIZE_TIME  9
#define SIZE_U32   5
#define SIZE_FLOAT 5
#define SIZE_ID    1

/* A text has 1 to 3 bytes in front of it. */
static size_t text_size(size_t length)
{
	return length + (length < 24 ? 1 : length <= UINT8_MAX ? 2 : 3);
}

#define SIZE_KEY(_key) sizeof(_key) /* 1 byte in front, and no zero at the end */

/* What follows after the states: the end of the list, "now", and the ends of the message */
#define SIZE_HELLO_END (SIZE_KEY("now") + SIZE_TIME + 3)

size_t telemetry_event_size(const struct telemetry_event_copy *event)
{
	size_t value = SIZE_TIME;

	if (event->value.type == TELEMETRY_VALUE_TEXT) {
		value = text_size(event->text_length);
	}

	return SIZE_LIST + SIZE_ID + SIZE_TIME + text_size(event->source_length) +
	       text_size(event->kind_length) + value;
}

size_t telemetry_hello_size(bool with_states)
{
	size_t size = SIZE_LIST + SIZE_ID + SIZE_LIST + SIZE_KEY("version") + SIZE_ID +
		      SIZE_KEY("device") + text_size(strlen(CONFIG_TELEMETRY_DEVICE_NAME)) +
		      SIZE_KEY("boot") + SIZE_TIME + SIZE_KEY("groups") + SIZE_LIST +
		      SIZE_KEY("states") + SIZE_LIST + SIZE_HELLO_END;

	STRUCT_SECTION_FOREACH(telemetry_group, group) {
		size += SIZE_LIST + SIZE_KEY("name") + text_size(strlen(group->name)) +
			SIZE_KEY("type") + SIZE_KEY("i16") + SIZE_KEY("period") + SIZE_U32 +
			SIZE_KEY("channels") + SIZE_LIST;
		for (size_t i = 0; i < group->channel_count; i++) {
			size += SIZE_LIST + SIZE_KEY("name") +
				text_size(strlen(group->channels[i].name)) + SIZE_KEY("unit") +
				text_size(strlen(group->channels[i].unit)) + SIZE_KEY("scale") +
				SIZE_FLOAT + SIZE_KEY("offset") + SIZE_FLOAT;
		}
	}
	if (!with_states) {
		return size;
	}
	STRUCT_SECTION_FOREACH(telemetry_state, state) {
		const struct telemetry_event_copy longest = {
			.value.type = TELEMETRY_VALUE_TEXT,
			.source_length = strnlen(state->source, CONFIG_TELEMETRY_NAME_SIZE),
			.kind_length = strnlen(state->kind, CONFIG_TELEMETRY_NAME_SIZE),
			.text_length = CONFIG_TELEMETRY_TEXT_SIZE,
		};

		size += telemetry_event_size(&longest);
	}

	return size;
}

/* Keep space for the end of hello. */
static size_t space_for_state(const zcbor_state_t *state)
{
	size_t space = state->payload_end - state->payload;

	return space > SIZE_HELLO_END ? space - SIZE_HELLO_END : 0;
}

int telemetry_encode_hello(uint8_t *buffer, size_t size, telemetry_get_state_t get_state,
			   struct telemetry_event_copy *copy)
{
	size_t groups;
	size_t states;
	bool ok;

	STRUCT_SECTION_COUNT(telemetry_group, &groups);
	STRUCT_SECTION_COUNT(telemetry_state, &states);

	ZCBOR_STATE_E(state, HELLO_DEPTH, buffer, size, 1);

	ok = zcbor_list_start_encode(state, HELLO_ITEMS) &&
	     zcbor_uint32_put(state, MESSAGE_HELLO) && zcbor_map_start_encode(state, HELLO_KEYS) &&
	     put_text(state, "version") && zcbor_uint32_put(state, PROTOCOL_VERSION) &&
	     put_text(state, "device") && put_text(state, CONFIG_TELEMETRY_DEVICE_NAME) &&
	     put_text(state, "boot") && zcbor_uint64_put(state, boot_number_get()) &&
	     put_text(state, "groups") && zcbor_list_start_encode(state, groups);
	STRUCT_SECTION_FOREACH(telemetry_group, group) {
		ok = ok && put_group(state, group);
	}
	ok = ok && zcbor_list_end_encode(state, groups) && put_text(state, "states") &&
	     zcbor_list_start_encode(state, states);
	STRUCT_SECTION_FOREACH(telemetry_state, known) {
		if (ok && get_state(known, space_for_state(state), copy)) {
			ok = put_event(state, copy);
		}
	}
	ok = ok && zcbor_list_end_encode(state, states) && put_text(state, "now") &&
	     zcbor_uint64_put(state, telemetry_now()) && zcbor_map_end_encode(state, HELLO_KEYS) &&
	     zcbor_list_end_encode(state, HELLO_ITEMS);

	return message_size(state, buffer, ok);
}

int telemetry_encode_block(uint8_t *buffer, size_t size, const struct telemetry_group *group,
			   uint64_t at, const uint8_t *data, size_t length)
{
	bool ok;

	ZCBOR_STATE_E(state, 1, buffer, size, 1);

	ok = zcbor_list_start_encode(state, BLOCK_ITEMS) &&
	     zcbor_uint32_put(state, MESSAGE_BLOCK) &&
	     zcbor_uint32_put(state, group_index(group)) && zcbor_uint64_put(state, at) &&
	     zcbor_uint32_put(state, group->period_us) && zcbor_uint32_put(state, ENCODING_RAW) &&
	     zcbor_bstr_encode_ptr(state, (const char *)data, length) &&
	     zcbor_list_end_encode(state, BLOCK_ITEMS);

	return message_size(state, buffer, ok);
}

int telemetry_encode_event(uint8_t *buffer, size_t size, struct telemetry_event_copy *event)
{
	ZCBOR_STATE_E(state, 1, buffer, size, 1);

	return message_size(state, buffer, put_event(state, event));
}

int telemetry_encode_lost(uint8_t *buffer, size_t size, const struct telemetry_group *group,
			  const struct telemetry_loss *lost)
{
	bool ok;

	ZCBOR_STATE_E(state, 1, buffer, size, 1);

	ok = zcbor_list_start_encode(state, LOST_ITEMS) && zcbor_uint32_put(state, MESSAGE_LOST) &&
	     zcbor_uint64_put(state, lost->first) && zcbor_uint64_put(state, lost->last) &&
	     (group == NULL ? zcbor_nil_put(state, NULL)
			    : zcbor_uint32_put(state, group_index(group))) &&
	     zcbor_uint32_put(state, lost->count) && zcbor_list_end_encode(state, LOST_ITEMS);

	return message_size(state, buffer, ok);
}
