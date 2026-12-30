/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * zcbor made this file, do not edit it. The command, in this folder:
 *
 * python3 ../../../../../../modules/lib/zcbor/zcbor/zcbor.py code --decode
 * --cddl ../../../../../subsys/telemetry/telemetry.cddl
 * --entry-types message --default-max-qty 8 --default-bit-size 64
 * --output-c telemetry_decode.c --output-h telemetry_decode.h
 * --output-h-types telemetry_decode_types.h --file-header "$(cat header.txt)"
 *
 * Generated using zcbor version 0.9.1
 * https://github.com/NordicSemiconductor/zcbor
 * Generated with a --default-max-qty of 8
 */

#ifndef TELEMETRY_DECODE_TYPES_H__
#define TELEMETRY_DECODE_TYPES_H__

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <zcbor_common.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Which value for --default-max-qty this file was created with.
 *
 *  The define is used in the other generated file to do a build-time
 *  compatibility check.
 *
 *  See `zcbor --help` for more information about --default-max-qty
 */
#define DEFAULT_MAX_QTY 8

struct map_boot {
	uint64_t map_boot;
};

struct channel_info {
	struct zcbor_string channel_info_name;
	struct zcbor_string channel_info_unit;
	float channel_info_scale;
	float channel_info_offset;
};

struct group_info {
	struct zcbor_string group_info_name;
	enum {
		group_info_type_i16_tstr_c,
		group_info_type_i32_tstr_c,
		group_info_type_f32_tstr_c,
	} group_info_type_choice;
	uint64_t group_info_period;
	struct channel_info group_info_channels_channel_info_m[8];
	size_t group_info_channels_channel_info_m_count;
};

struct event {
	uint64_t event_at;
	struct zcbor_string event_source;
	struct zcbor_string event_kind;
	union {
		struct zcbor_string event_value_tstr;
		int64_t event_value_int;
		float event_value_float32;
		bool event_value_bool;
	};
	enum {
		event_value_tstr_c,
		event_value_int_c,
		event_value_float32_c,
		event_value_bool_c,
		event_value_null_m_c,
	} event_value_choice;
};

struct hello {
	struct zcbor_string map_device;
	struct map_boot map_boot;
	bool map_boot_present;
	struct group_info map_groups_group_info_m[8];
	size_t map_groups_group_info_m_count;
	struct event map_states_event_m[8];
	size_t map_states_event_m_count;
	uint64_t map_now;
};

struct block {
	uint64_t block_group;
	uint64_t block_at;
	uint64_t block_period;
	uint64_t block_encoding;
	struct zcbor_string block_data;
};

struct lost {
	uint64_t lost_first;
	uint64_t lost_last;
	union {
		uint64_t lost_group_uint;
	};
	enum {
		lost_group_uint_c,
		lost_group_null_m_c,
	} lost_group_choice;
	uint64_t lost_count;
};

struct message_r {
	union {
		struct hello message_hello_m;
		struct block message_block_m;
		struct event message_event_m;
		struct lost message_lost_m;
	};
	enum {
		message_hello_m_c,
		message_block_m_c,
		message_event_m_c,
		message_lost_m_c,
	} message_choice;
};

#ifdef __cplusplus
}
#endif

#endif /* TELEMETRY_DECODE_TYPES_H__ */
