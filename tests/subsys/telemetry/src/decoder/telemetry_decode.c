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

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
#include <string.h>
#include "zcbor_decode.h"
#include "telemetry_decode.h"
#include "zcbor_print.h"

#if DEFAULT_MAX_QTY != 8
#error "The type file was generated with a different default_max_qty than this file"
#endif

#define log_result(state, result, func)                                                            \
	do {                                                                                       \
		if (!result) {                                                                     \
			zcbor_trace_file(state);                                                   \
			zcbor_log("%s error: %s\r\n", func,                                        \
				  zcbor_error_str(zcbor_peek_error(state)));                       \
		} else {                                                                           \
			zcbor_log("%s success\r\n", func);                                         \
		}                                                                                  \
	} while (0)

static bool decode_repeated_map_boot(zcbor_state_t *state, struct map_boot *result);
static bool decode_channel_info(zcbor_state_t *state, struct channel_info *result);
static bool decode_group_info(zcbor_state_t *state, struct group_info *result);
static bool decode_event(zcbor_state_t *state, struct event *result);
static bool decode_hello(zcbor_state_t *state, struct hello *result);
static bool decode_block(zcbor_state_t *state, struct block *result);
static bool decode_lost(zcbor_state_t *state, struct lost *result);
static bool decode_message(zcbor_state_t *state, struct message_r *result);

static bool decode_repeated_map_boot(zcbor_state_t *state, struct map_boot *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;

	bool res = ((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"boot",
						  tmp_str.len = sizeof("boot") - 1, &tmp_str))))) &&
		     (zcbor_uint64_decode(state, (&(*result).map_boot)))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_channel_info(zcbor_state_t *state, struct channel_info *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;

	bool res = (((
		zcbor_map_start_decode(state) &&
		(((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"name",
						tmp_str.len = sizeof("name") - 1, &tmp_str))))) &&
		   (zcbor_tstr_decode(state, (&(*result).channel_info_name)))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"unit",
						tmp_str.len = sizeof("unit") - 1, &tmp_str))))) &&
		   (zcbor_tstr_decode(state, (&(*result).channel_info_unit)))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"scale",
						tmp_str.len = sizeof("scale") - 1, &tmp_str))))) &&
		   (zcbor_float32_decode(state, (&(*result).channel_info_scale)))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"offset",
						tmp_str.len = sizeof("offset") - 1, &tmp_str))))) &&
		   (zcbor_float32_decode(state, (&(*result).channel_info_offset))))) ||
		 (zcbor_list_map_end_force_decode(state), false)) &&
		zcbor_map_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_group_info(zcbor_state_t *state, struct group_info *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;
	bool int_res;

	bool res = (((
		zcbor_map_start_decode(state) &&
		(((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"name",
						tmp_str.len = sizeof("name") - 1, &tmp_str))))) &&
		   (zcbor_tstr_decode(state, (&(*result).group_info_name)))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"type",
						tmp_str.len = sizeof("type") - 1, &tmp_str))))) &&
		   (zcbor_union_start_code(state) &&
		    (int_res = ((((zcbor_tstr_expect(
					 state, ((tmp_str.value = (uint8_t *)"i16",
						  tmp_str.len = sizeof("i16") - 1, &tmp_str))))) &&
				 (((*result).group_info_type_choice = group_info_type_i16_tstr_c),
				  true)) ||
				(((zcbor_tstr_expect(
					 state, ((tmp_str.value = (uint8_t *)"i32",
						  tmp_str.len = sizeof("i32") - 1, &tmp_str))))) &&
				 (((*result).group_info_type_choice = group_info_type_i32_tstr_c),
				  true)) ||
				(((zcbor_tstr_expect(
					 state, ((tmp_str.value = (uint8_t *)"f32",
						  tmp_str.len = sizeof("f32") - 1, &tmp_str))))) &&
				 (((*result).group_info_type_choice = group_info_type_f32_tstr_c),
				  true))),
		     zcbor_union_end_code(state), int_res))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"period",
						tmp_str.len = sizeof("period") - 1, &tmp_str))))) &&
		   (zcbor_uint64_decode(state, (&(*result).group_info_period)))) &&
		  (((zcbor_tstr_expect(state,
				       ((tmp_str.value = (uint8_t *)"channels",
					 tmp_str.len = sizeof("channels") - 1, &tmp_str))))) &&
		   (zcbor_list_start_decode(state) &&
		    ((zcbor_multi_decode(1, 8, &(*result).group_info_channels_channel_info_m_count,
					 (zcbor_decoder_t *)decode_channel_info, state,
					 (*&(*result).group_info_channels_channel_info_m),
					 sizeof(struct channel_info))) ||
		     (zcbor_list_map_end_force_decode(state), false)) &&
		    zcbor_list_end_decode(state)))) ||
		 (zcbor_list_map_end_force_decode(state), false)) &&
		zcbor_map_end_decode(state))));

	if (false) {
		/* For testing that the types of the arguments are correct.
		 * A compiler error here means a bug in zcbor.
		 */
		decode_channel_info(state, (*&(*result).group_info_channels_channel_info_m));
	}

	log_result(state, res, __func__);
	return res;
}

static bool decode_event(zcbor_state_t *state, struct event *result)
{
	zcbor_log("%s\r\n", __func__);
	bool int_res;

	bool res = ((
		(zcbor_list_start_decode(state) &&
		 ((((zcbor_uint64_expect(state, (2)))) &&
		   ((zcbor_uint64_decode(state, (&(*result).event_at)))) &&
		   ((zcbor_tstr_decode(state, (&(*result).event_source)))) &&
		   ((zcbor_tstr_decode(state, (&(*result).event_kind)))) &&
		   ((zcbor_union_start_code(state) &&
		     (int_res =
			      ((((zcbor_tstr_decode(state, (&(*result).event_value_tstr)))) &&
				(((*result).event_value_choice = event_value_tstr_c), true)) ||
			       (((zcbor_int64_decode(state, (&(*result).event_value_int)))) &&
				(((*result).event_value_choice = event_value_int_c), true)) ||
			       (((zcbor_float32_decode(state, (&(*result).event_value_float32)))) &&
				(((*result).event_value_choice = event_value_float32_c), true)) ||
			       (((zcbor_bool_decode(state, (&(*result).event_value_bool)))) &&
				(((*result).event_value_choice = event_value_bool_c), true)) ||
			       (((zcbor_nil_expect(state, NULL))) &&
				(((*result).event_value_choice = event_value_null_m_c), true))),
		      zcbor_union_end_code(state), int_res)))) ||
		  (zcbor_list_map_end_force_decode(state), false)) &&
		 zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_hello(zcbor_state_t *state, struct hello *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;

	bool res =
		(((zcbor_list_start_decode(state) &&
		   ((((zcbor_uint64_expect(state, (0)))) &&
		     ((zcbor_map_start_decode(state) &&
		       (((((zcbor_tstr_expect(
				  state, ((tmp_str.value = (uint8_t *)"version",
					   tmp_str.len = sizeof("version") - 1, &tmp_str))))) &&
			  (zcbor_uint64_expect(state, (1)))) &&
			 (((zcbor_tstr_expect(state,
					      ((tmp_str.value = (uint8_t *)"device",
						tmp_str.len = sizeof("device") - 1, &tmp_str))))) &&
			  (zcbor_tstr_decode(state, (&(*result).map_device)))) &&
			 zcbor_present_decode(&((*result).map_boot_present),
					      (zcbor_decoder_t *)decode_repeated_map_boot, state,
					      (&(*result).map_boot)) &&
			 (((zcbor_tstr_expect(state,
					      ((tmp_str.value = (uint8_t *)"groups",
						tmp_str.len = sizeof("groups") - 1, &tmp_str))))) &&
			  (zcbor_list_start_decode(state) &&
			   ((zcbor_multi_decode(0, 8, &(*result).map_groups_group_info_m_count,
						(zcbor_decoder_t *)decode_group_info, state,
						(*&(*result).map_groups_group_info_m),
						sizeof(struct group_info))) ||
			    (zcbor_list_map_end_force_decode(state), false)) &&
			   zcbor_list_end_decode(state))) &&
			 (((zcbor_tstr_expect(state,
					      ((tmp_str.value = (uint8_t *)"states",
						tmp_str.len = sizeof("states") - 1, &tmp_str))))) &&
			  (zcbor_list_start_decode(state) &&
			   ((zcbor_multi_decode(0, 8, &(*result).map_states_event_m_count,
						(zcbor_decoder_t *)decode_event, state,
						(*&(*result).map_states_event_m),
						sizeof(struct event))) ||
			    (zcbor_list_map_end_force_decode(state), false)) &&
			   zcbor_list_end_decode(state))) &&
			 (((zcbor_tstr_expect(state,
					      ((tmp_str.value = (uint8_t *)"now",
						tmp_str.len = sizeof("now") - 1, &tmp_str))))) &&
			  (zcbor_uint64_decode(state, (&(*result).map_now))))) ||
			(zcbor_list_map_end_force_decode(state), false)) &&
		       zcbor_map_end_decode(state)))) ||
		    (zcbor_list_map_end_force_decode(state), false)) &&
		   zcbor_list_end_decode(state))));

	if (false) {
		/* For testing that the types of the arguments are correct.
		 * A compiler error here means a bug in zcbor.
		 */
		decode_group_info(state, (*&(*result).map_groups_group_info_m));
		decode_event(state, (*&(*result).map_states_event_m));
		decode_repeated_map_boot(state, (&(*result).map_boot));
	}

	log_result(state, res, __func__);
	return res;
}

static bool decode_block(zcbor_state_t *state, struct block *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = (((zcbor_list_start_decode(state) &&
		      ((((zcbor_uint64_expect(state, (1)))) &&
			((zcbor_uint64_decode(state, (&(*result).block_group)))) &&
			((zcbor_uint64_decode(state, (&(*result).block_at)))) &&
			((zcbor_uint64_decode(state, (&(*result).block_period)))) &&
			((zcbor_uint64_decode(state, (&(*result).block_encoding)))) &&
			((zcbor_bstr_decode(state, (&(*result).block_data))))) ||
		       (zcbor_list_map_end_force_decode(state), false)) &&
		      zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_lost(zcbor_state_t *state, struct lost *result)
{
	zcbor_log("%s\r\n", __func__);
	bool int_res;

	bool res =
		(((zcbor_list_start_decode(state) &&
		   ((((zcbor_uint64_expect(state, (3)))) &&
		     ((zcbor_uint64_decode(state, (&(*result).lost_first)))) &&
		     ((zcbor_uint64_decode(state, (&(*result).lost_last)))) &&
		     ((zcbor_union_start_code(state) &&
		       (int_res = ((((zcbor_uint64_decode(state, (&(*result).lost_group_uint)))) &&
				    (((*result).lost_group_choice = lost_group_uint_c), true)) ||
				   (((zcbor_nil_expect(state, NULL))) &&
				    (((*result).lost_group_choice = lost_group_null_m_c), true))),
			zcbor_union_end_code(state), int_res))) &&
		     ((zcbor_uint64_decode(state, (&(*result).lost_count))))) ||
		    (zcbor_list_map_end_force_decode(state), false)) &&
		   zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_message(zcbor_state_t *state, struct message_r *result)
{
	zcbor_log("%s\r\n", __func__);
	bool int_res;

	bool res = (((zcbor_union_start_code(state) &&
		      (int_res = ((((decode_hello(state, (&(*result).message_hello_m)))) &&
				   (((*result).message_choice = message_hello_m_c), true)) ||
				  (zcbor_union_elem_code(state) &&
				   (((decode_block(state, (&(*result).message_block_m)))) &&
				    (((*result).message_choice = message_block_m_c), true))) ||
				  (zcbor_union_elem_code(state) &&
				   (((decode_event(state, (&(*result).message_event_m)))) &&
				    (((*result).message_choice = message_event_m_c), true))) ||
				  (zcbor_union_elem_code(state) &&
				   (((decode_lost(state, (&(*result).message_lost_m)))) &&
				    (((*result).message_choice = message_lost_m_c), true)))),
		       zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

int cbor_decode_message(const uint8_t *payload, size_t payload_len, struct message_r *result,
			size_t *payload_len_out)
{
	zcbor_state_t states[9];

	return zcbor_entry_function(payload, payload_len, (void *)result, payload_len_out, states,
				    (zcbor_decoder_t *)decode_message,
				    sizeof(states) / sizeof(zcbor_state_t), 1);
}
