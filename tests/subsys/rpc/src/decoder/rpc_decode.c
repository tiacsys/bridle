/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * zcbor made this file, do not edit it. The command, in this folder:
 *
 * python3 ../../../../../../modules/lib/zcbor/zcbor/zcbor.py code --decode
 * --cddl ../../../../../subsys/rpc/rpc.cddl
 * --entry-types from_device item --default-max-qty 8 --default-bit-size 64
 * --output-c rpc_decode.c --output-h rpc_decode.h
 * --output-h-types rpc_decode_types.h --file-header "$(cat header.txt)"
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
#include "rpc_decode.h"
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

static bool decode_repeated_map_app(zcbor_state_t *state, struct map_app *result);
static bool decode_session(zcbor_state_t *state, struct session *result);
static bool decode_claim(zcbor_state_t *state, struct claim *result);
static bool decode_hello(zcbor_state_t *state, struct hello *result);
static bool decode_value(zcbor_state_t *state, struct value_r *result);
static bool decode_field_value(zcbor_state_t *state, struct field_value_r *result);
static bool decode_repeated_fields_field_value_m(zcbor_state_t *state,
						 struct fields_field_value_m *result);
static bool decode_fields(zcbor_state_t *state, struct fields *result);
static bool decode_result(zcbor_state_t *state, struct result *result);
static bool decode_error_code(zcbor_state_t *state, struct error_code_r *result);
static bool decode_error(zcbor_state_t *state, struct error *result);
static bool decode_description(zcbor_state_t *state, struct description *result);
static bool decode_alive(zcbor_state_t *state, void *result);
static bool decode_bye(zcbor_state_t *state, void *result);
static bool decode_claim_event(zcbor_state_t *state, struct claim_event *result);
static bool decode_other_event(zcbor_state_t *state, struct other_event *result);
static bool decode_event(zcbor_state_t *state, struct event_r *result);
static bool decode_group_item(zcbor_state_t *state, struct group_item *result);
static bool decode_access(zcbor_state_t *state, struct access_r *result);
static bool decode_type(zcbor_state_t *state, struct type_r *result);
static bool decode_repeated_param_min(zcbor_state_t *state, struct param_min_r *result);
static bool decode_repeated_param_max(zcbor_state_t *state, struct param_max_r *result);
static bool decode_repeated_values_value_m(zcbor_state_t *state, struct values_value_m *result);
static bool decode_values(zcbor_state_t *state, struct values *result);
static bool decode_param_value(zcbor_state_t *state, struct param_value_r *result);
static bool decode_repeated_param_default(zcbor_state_t *state, struct param_default *result);
static bool decode_param(zcbor_state_t *state, struct param *result);
static bool decode_field(zcbor_state_t *state, struct field *result);
static bool decode_method_item(zcbor_state_t *state, struct method_item *result);
static bool decode_item(zcbor_state_t *state, struct item_r *result);
static bool decode_from_device(zcbor_state_t *state, struct from_device_r *result);

static bool decode_repeated_map_app(zcbor_state_t *state, struct map_app *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;

	bool res = ((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"app",
						  tmp_str.len = sizeof("app") - 1, &tmp_str))))) &&
		     (zcbor_tstr_decode(state, (&(*result).map_app)))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_session(zcbor_state_t *state, struct session *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = (((zcbor_list_start_decode(state) &&
		      ((((zcbor_uint64_decode(state, (&(*result).session_boot)))) &&
			((zcbor_uint64_decode(state, (&(*result).session_count))) &&
			 ((((((*result).session_count <= UINT32_MAX)) ||
			    (zcbor_error(state, ZCBOR_ERR_WRONG_RANGE), false))) ||
			  (zcbor_error(state, ZCBOR_ERR_WRONG_RANGE), false)))) ||
		       (zcbor_list_map_end_force_decode(state), false)) &&
		      zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_claim(zcbor_state_t *state, struct claim *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;
	bool int_res;

	bool res = (((
		zcbor_map_start_decode(state) &&
		(((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"reason",
						tmp_str.len = sizeof("reason") - 1, &tmp_str))))) &&
		   (zcbor_tstr_decode(state, (&(*result).claim_reason)))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"free",
						tmp_str.len = sizeof("free") - 1, &tmp_str))))) &&
		   (zcbor_union_start_code(state) &&
		    (int_res = ((((zcbor_tstr_decode(state, (&(*result).claim_free_tstr)))) &&
				 (((*result).claim_free_choice = claim_free_tstr_c), true)) ||
				(((zcbor_nil_expect(state, NULL))) &&
				 (((*result).claim_free_choice = claim_free_null_m_c), true))),
		     zcbor_union_end_code(state), int_res)))) ||
		 (zcbor_list_map_end_force_decode(state), false)) &&
		zcbor_map_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_hello(zcbor_state_t *state, struct hello *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;
	bool int_res;

	bool res = (((
		zcbor_list_start_decode(state) &&
		((((zcbor_uint64_expect(state, (1)))) &&
		  ((zcbor_map_start_decode(state) &&
		    (((((zcbor_tstr_expect(state,
					   ((tmp_str.value = (uint8_t *)"version",
					     tmp_str.len = sizeof("version") - 1, &tmp_str))))) &&
		       (zcbor_uint64_expect(state, (1)))) &&
		      (((zcbor_tstr_expect(state,
					   ((tmp_str.value = (uint8_t *)"device",
					     tmp_str.len = sizeof("device") - 1, &tmp_str))))) &&
		       (zcbor_tstr_decode(state, (&(*result).map_device)))) &&
		      zcbor_present_decode(&((*result).map_app_present),
					   (zcbor_decoder_t *)decode_repeated_map_app, state,
					   (&(*result).map_app)) &&
		      (((zcbor_tstr_expect(state,
					   ((tmp_str.value = (uint8_t *)"session",
					     tmp_str.len = sizeof("session") - 1, &tmp_str))))) &&
		       (decode_session(state, (&(*result).map_session)))) &&
		      (((zcbor_tstr_expect(state,
					   ((tmp_str.value = (uint8_t *)"resumed",
					     tmp_str.len = sizeof("resumed") - 1, &tmp_str))))) &&
		       (zcbor_bool_decode(state, (&(*result).map_resumed)))) &&
		      (((zcbor_tstr_expect(state,
					   ((tmp_str.value = (uint8_t *)"checksum",
					     tmp_str.len = sizeof("checksum") - 1, &tmp_str))))) &&
		       (zcbor_uint64_decode(state, (&(*result).map_checksum))) &&
		       ((((((*result).map_checksum <= UINT32_MAX)) ||
			  (zcbor_error(state, ZCBOR_ERR_WRONG_RANGE), false))) ||
			(zcbor_error(state, ZCBOR_ERR_WRONG_RANGE), false))) &&
		      (((zcbor_tstr_expect(state,
					   ((tmp_str.value = (uint8_t *)"items",
					     tmp_str.len = sizeof("items") - 1, &tmp_str))))) &&
		       (zcbor_uint64_decode(state, (&(*result).map_items)))) &&
		      (((zcbor_tstr_expect(state,
					   ((tmp_str.value = (uint8_t *)"size",
					     tmp_str.len = sizeof("size") - 1, &tmp_str))))) &&
		       (zcbor_uint64_decode(state, (&(*result).map_size)))) &&
		      (((zcbor_tstr_expect(state,
					   ((tmp_str.value = (uint8_t *)"interval",
					     tmp_str.len = sizeof("interval") - 1, &tmp_str))))) &&
		       (zcbor_uint64_decode(state, (&(*result).map_interval)))) &&
		      (((zcbor_tstr_expect(state,
					   ((tmp_str.value = (uint8_t *)"missed",
					     tmp_str.len = sizeof("missed") - 1, &tmp_str))))) &&
		       (zcbor_uint64_decode(state, (&(*result).map_missed)))) &&
		      (((zcbor_tstr_expect(state,
					   ((tmp_str.value = (uint8_t *)"claim",
					     tmp_str.len = sizeof("claim") - 1, &tmp_str))))) &&
		       (zcbor_union_start_code(state) &&
			(int_res = ((((decode_claim(state, (&(*result).map_claim_claim_m)))) &&
				     (((*result).map_claim_choice = map_claim_claim_m_c), true)) ||
				    (zcbor_union_elem_code(state) &&
				     (((zcbor_nil_expect(state, NULL))) &&
				      (((*result).map_claim_choice = map_claim_null_m_c), true)))),
			 zcbor_union_end_code(state), int_res)))) ||
		     (zcbor_list_map_end_force_decode(state), false)) &&
		    zcbor_map_end_decode(state)))) ||
		 (zcbor_list_map_end_force_decode(state), false)) &&
		zcbor_list_end_decode(state))));

	if (false) {
		/* For testing that the types of the arguments are correct.
		 * A compiler error here means a bug in zcbor.
		 */
		decode_repeated_map_app(state, (&(*result).map_app));
	}

	log_result(state, res, __func__);
	return res;
}

static bool decode_value(zcbor_state_t *state, struct value_r *result)
{
	zcbor_log("%s\r\n", __func__);
	bool int_res;

	bool res = (((zcbor_union_start_code(state) &&
		      (int_res = ((((zcbor_bool_decode(state, (&(*result).value_bool)))) &&
				   (((*result).value_choice = value_bool_c), true)) ||
				  (((zcbor_int64_decode(state, (&(*result).value_int)))) &&
				   (((*result).value_choice = value_int_c), true)) ||
				  (((zcbor_float_decode(state, (&(*result).value_float)))) &&
				   (((*result).value_choice = value_float_c), true)) ||
				  (((zcbor_tstr_decode(state, (&(*result).value_tstr)))) &&
				   (((*result).value_choice = value_tstr_c), true))),
		       zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_field_value(zcbor_state_t *state, struct field_value_r *result)
{
	zcbor_log("%s\r\n", __func__);
	bool int_res;

	bool res =
		(((zcbor_union_start_code(state) &&
		   (int_res = ((((decode_value(state, (&(*result).field_value_value_m)))) &&
				(((*result).field_value_choice = field_value_value_m_c), true)) ||
			       (zcbor_union_elem_code(state) &&
				(((zcbor_bstr_decode(state, (&(*result).field_value_bstr)))) &&
				 (((*result).field_value_choice = field_value_bstr_c), true))) ||
			       (((zcbor_nil_expect(state, NULL))) &&
				(((*result).field_value_choice = field_value_null_m_c), true))),
		    zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_repeated_fields_field_value_m(zcbor_state_t *state,
						 struct fields_field_value_m *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = ((((zcbor_tstr_decode(state, (&(*result).fields_field_value_m_key)))) &&
		     (decode_field_value(state, (&(*result).fields_field_value_m)))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_fields(zcbor_state_t *state, struct fields *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = (((zcbor_map_start_decode(state) &&
		      ((zcbor_multi_decode(0, 8, &(*result).fields_field_value_m_count,
					   (zcbor_decoder_t *)decode_repeated_fields_field_value_m,
					   state, (*&(*result).fields_field_value_m),
					   sizeof(struct fields_field_value_m))) ||
		       (zcbor_list_map_end_force_decode(state), false)) &&
		      zcbor_map_end_decode(state))));

	if (false) {
		/* For testing that the types of the arguments are correct.
		 * A compiler error here means a bug in zcbor.
		 */
		decode_repeated_fields_field_value_m(state, (*&(*result).fields_field_value_m));
	}

	log_result(state, res, __func__);
	return res;
}

static bool decode_result(zcbor_state_t *state, struct result *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = (((zcbor_list_start_decode(state) &&
		      ((((zcbor_uint64_expect(state, (3)))) &&
			((zcbor_uint64_decode(state, (&(*result).result_id))) &&
			 ((((((*result).result_id <= UINT32_MAX)) ||
			    (zcbor_error(state, ZCBOR_ERR_WRONG_RANGE), false))) ||
			  (zcbor_error(state, ZCBOR_ERR_WRONG_RANGE), false))) &&
			((decode_fields(state, (&(*result).result_fields_m))))) ||
		       (zcbor_list_map_end_force_decode(state), false)) &&
		      zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_error_code(zcbor_state_t *state, struct error_code_r *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = (((((zcbor_uint_decode(state, &(*result).error_code_choice,
					  sizeof((*result).error_code_choice)))) &&
		      ((((((*result).error_code_choice == error_code_malformed_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_version_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_refused_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_closed_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_no_method_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_bad_param_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_out_of_range_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_busy_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_not_found_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_bad_state_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_failed_m_c) && ((1))) ||
			 (((*result).error_code_choice == error_code_too_large_m_c) && ((1)))) ||
			(zcbor_error(state, ZCBOR_ERR_WRONG_VALUE), false))))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_error(zcbor_state_t *state, struct error *result)
{
	zcbor_log("%s\r\n", __func__);
	bool int_res;

	bool res =
		(((zcbor_list_start_decode(state) &&
		   ((((zcbor_uint64_expect(state, (4)))) &&
		     ((zcbor_union_start_code(state) &&
		       (int_res = ((((zcbor_uint64_decode(state, (&(*result).error_id_u32_m))) &&
				     ((((((*result).error_id_u32_m <= UINT32_MAX)) ||
					(zcbor_error(state, ZCBOR_ERR_WRONG_RANGE), false))) ||
				      (zcbor_error(state, ZCBOR_ERR_WRONG_RANGE), false))) &&
				    (((*result).error_id_choice = error_id_u32_m_c), true)) ||
				   (zcbor_union_elem_code(state) &&
				    (((zcbor_nil_expect(state, NULL))) &&
				     (((*result).error_id_choice = error_id_null_m_c), true)))),
			zcbor_union_end_code(state), int_res))) &&
		     ((decode_error_code(state, (&(*result).error_code)))) &&
		     ((zcbor_tstr_decode(state, (&(*result).error_reason)))) &&
		     ((zcbor_union_start_code(state) &&
		       (int_res = ((((zcbor_tstr_decode(state, (&(*result).error_wrong_tstr)))) &&
				    (((*result).error_wrong_choice = error_wrong_tstr_c), true)) ||
				   (((zcbor_nil_expect(state, NULL))) &&
				    (((*result).error_wrong_choice = error_wrong_null_m_c), true))),
			zcbor_union_end_code(state), int_res)))) ||
		    (zcbor_list_map_end_force_decode(state), false)) &&
		   zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_description(zcbor_state_t *state, struct description *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = (((zcbor_list_start_decode(state) &&
		      ((((zcbor_uint64_expect(state, (6)))) &&
			((zcbor_uint64_decode(state, (&(*result).description_id))) &&
			 ((((((*result).description_id <= UINT32_MAX)) ||
			    (zcbor_error(state, ZCBOR_ERR_WRONG_RANGE), false))) ||
			  (zcbor_error(state, ZCBOR_ERR_WRONG_RANGE), false))) &&
			((zcbor_bstr_decode(state, (&(*result).description_content))))) ||
		       (zcbor_list_map_end_force_decode(state), false)) &&
		      zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_alive(zcbor_state_t *state, void *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = (((zcbor_list_start_decode(state) &&
		      ((((zcbor_uint64_expect(state, (7))))) ||
		       (zcbor_list_map_end_force_decode(state), false)) &&
		      zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_bye(zcbor_state_t *state, void *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = (((zcbor_list_start_decode(state) &&
		      ((((zcbor_uint64_expect(state, (8))))) ||
		       (zcbor_list_map_end_force_decode(state), false)) &&
		      zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_claim_event(zcbor_state_t *state, struct claim_event *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;
	bool int_res;

	bool res = ((
		(zcbor_list_start_decode(state) &&
		 ((((zcbor_uint64_expect(state, (9)))) &&
		   ((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"rpc",
						tmp_str.len = sizeof("rpc") - 1, &tmp_str))))) &&
		   ((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"claim",
						tmp_str.len = sizeof("claim") - 1, &tmp_str))))) &&
		   ((zcbor_union_start_code(state) &&
		     (int_res =
			      ((((decode_claim(state, (&(*result).claim_event_current_claim_m)))) &&
				(((*result).claim_event_current_choice =
					  claim_event_current_claim_m_c),
				 true)) ||
			       (zcbor_union_elem_code(state) &&
				(((zcbor_nil_expect(state, NULL))) &&
				 (((*result).claim_event_current_choice =
					   claim_event_current_null_m_c),
				  true)))),
		      zcbor_union_end_code(state), int_res)))) ||
		  (zcbor_list_map_end_force_decode(state), false)) &&
		 zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_other_event(zcbor_state_t *state, struct other_event *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = (((zcbor_list_start_decode(state) &&
		      ((((zcbor_uint64_expect(state, (9)))) &&
			((zcbor_tstr_decode(state, (&(*result).other_event_group)))) &&
			((zcbor_tstr_decode(state, (&(*result).other_event_name)))) &&
			((decode_fields(state, (&(*result).other_event_fields_m))))) ||
		       (zcbor_list_map_end_force_decode(state), false)) &&
		      zcbor_list_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_event(zcbor_state_t *state, struct event_r *result)
{
	zcbor_log("%s\r\n", __func__);
	bool int_res;

	bool res = (((zcbor_union_start_code(state) &&
		      (int_res = ((((decode_claim_event(state, (&(*result).claim_event_m)))) &&
				   (((*result).event_choice = claim_event_m_c), true)) ||
				  (zcbor_union_elem_code(state) &&
				   (((decode_other_event(state, (&(*result).other_event_m)))) &&
				    (((*result).event_choice = other_event_m_c), true)))),
		       zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_group_item(zcbor_state_t *state, struct group_item *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;

	bool res = ((
		(zcbor_map_start_decode(state) &&
		 (((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"group",
						 tmp_str.len = sizeof("group") - 1, &tmp_str))))) &&
		    (zcbor_tstr_decode(state, (&(*result).group_item_group)))) &&
		   (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"help",
						 tmp_str.len = sizeof("help") - 1, &tmp_str))))) &&
		    (zcbor_tstr_decode(state, (&(*result).group_item_help))))) ||
		  (zcbor_list_map_end_force_decode(state), false)) &&
		 zcbor_map_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_access(zcbor_state_t *state, struct access_r *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;
	bool int_res;

	bool res =
		(((zcbor_union_start_code(state) &&
		   (int_res = ((((zcbor_tstr_expect(
					state, ((tmp_str.value = (uint8_t *)"reads",
						 tmp_str.len = sizeof("reads") - 1, &tmp_str))))) &&
				(((*result).access_choice = access_reads_tstr_c), true)) ||
			       (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"controls",
							     tmp_str.len = sizeof("controls") - 1,
							     &tmp_str))))) &&
				(((*result).access_choice = access_controls_tstr_c), true)) ||
			       (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"always",
							     tmp_str.len = sizeof("always") - 1,
							     &tmp_str))))) &&
				(((*result).access_choice = access_always_tstr_c), true))),
		    zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_type(zcbor_state_t *state, struct type_r *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;
	bool int_res;

	bool res =
		(((zcbor_union_start_code(state) &&
		   (int_res = ((((zcbor_tstr_expect(
					state, ((tmp_str.value = (uint8_t *)"bool",
						 tmp_str.len = sizeof("bool") - 1, &tmp_str))))) &&
				(((*result).type_choice = type_bool_tstr_c), true)) ||
			       (((zcbor_tstr_expect(
					state, ((tmp_str.value = (uint8_t *)"i32",
						 tmp_str.len = sizeof("i32") - 1, &tmp_str))))) &&
				(((*result).type_choice = type_i32_tstr_c), true)) ||
			       (((zcbor_tstr_expect(
					state, ((tmp_str.value = (uint8_t *)"u32",
						 tmp_str.len = sizeof("u32") - 1, &tmp_str))))) &&
				(((*result).type_choice = type_u32_tstr_c), true)) ||
			       (((zcbor_tstr_expect(
					state, ((tmp_str.value = (uint8_t *)"i64",
						 tmp_str.len = sizeof("i64") - 1, &tmp_str))))) &&
				(((*result).type_choice = type_i64_tstr_c), true)) ||
			       (((zcbor_tstr_expect(
					state, ((tmp_str.value = (uint8_t *)"f32",
						 tmp_str.len = sizeof("f32") - 1, &tmp_str))))) &&
				(((*result).type_choice = type_f32_tstr_c), true)) ||
			       (((zcbor_tstr_expect(
					state, ((tmp_str.value = (uint8_t *)"text",
						 tmp_str.len = sizeof("text") - 1, &tmp_str))))) &&
				(((*result).type_choice = type_text_tstr_c), true)) ||
			       (((zcbor_tstr_expect(
					state, ((tmp_str.value = (uint8_t *)"bytes",
						 tmp_str.len = sizeof("bytes") - 1, &tmp_str))))) &&
				(((*result).type_choice = type_bytes_tstr_c), true))),
		    zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_repeated_param_min(zcbor_state_t *state, struct param_min_r *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;
	bool int_res;

	bool res = ((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"min",
						  tmp_str.len = sizeof("min") - 1, &tmp_str))))) &&
		     (zcbor_union_start_code(state) &&
		      (int_res = ((((zcbor_int64_decode(state, (&(*result).param_min_int)))) &&
				   (((*result).param_min_choice = param_min_int_c), true)) ||
				  (((zcbor_float_decode(state, (&(*result).param_min_float)))) &&
				   (((*result).param_min_choice = param_min_float_c), true))),
		       zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_repeated_param_max(zcbor_state_t *state, struct param_max_r *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;
	bool int_res;

	bool res = ((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"max",
						  tmp_str.len = sizeof("max") - 1, &tmp_str))))) &&
		     (zcbor_union_start_code(state) &&
		      (int_res = ((((zcbor_int64_decode(state, (&(*result).param_max_int)))) &&
				   (((*result).param_max_choice = param_max_int_c), true)) ||
				  (((zcbor_float_decode(state, (&(*result).param_max_float)))) &&
				   (((*result).param_max_choice = param_max_float_c), true))),
		       zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_repeated_values_value_m(zcbor_state_t *state, struct values_value_m *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = ((((zcbor_tstr_decode(state, (&(*result).values_value_m_key)))) &&
		     (decode_value(state, (&(*result).values_value_m)))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_values(zcbor_state_t *state, struct values *result)
{
	zcbor_log("%s\r\n", __func__);

	bool res = (((zcbor_map_start_decode(state) &&
		      ((zcbor_multi_decode(0, 8, &(*result).values_value_m_count,
					   (zcbor_decoder_t *)decode_repeated_values_value_m, state,
					   (*&(*result).values_value_m),
					   sizeof(struct values_value_m))) ||
		       (zcbor_list_map_end_force_decode(state), false)) &&
		      zcbor_map_end_decode(state))));

	if (false) {
		/* For testing that the types of the arguments are correct.
		 * A compiler error here means a bug in zcbor.
		 */
		decode_repeated_values_value_m(state, (*&(*result).values_value_m));
	}

	log_result(state, res, __func__);
	return res;
}

static bool decode_param_value(zcbor_state_t *state, struct param_value_r *result)
{
	zcbor_log("%s\r\n", __func__);
	bool int_res;

	bool res =
		(((zcbor_union_start_code(state) &&
		   (int_res = ((((decode_value(state, (&(*result).param_value_value_m)))) &&
				(((*result).param_value_choice = param_value_value_m_c), true)) ||
			       (zcbor_union_elem_code(state) &&
				(((zcbor_bstr_decode(state, (&(*result).param_value_bstr)))) &&
				 (((*result).param_value_choice = param_value_bstr_c), true))) ||
			       (((decode_values(state, (&(*result).param_value_values_m)))) &&
				(((*result).param_value_choice = param_value_values_m_c), true))),
		    zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_repeated_param_default(zcbor_state_t *state, struct param_default *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;

	bool res =
		((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"default",
					       tmp_str.len = sizeof("default") - 1, &tmp_str))))) &&
		  (decode_param_value(state, (&(*result).param_default)))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_param(zcbor_state_t *state, struct param *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;
	bool int_res;

	bool res = (((
		zcbor_map_start_decode(state) &&
		(((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"name",
						tmp_str.len = sizeof("name") - 1, &tmp_str))))) &&
		   (zcbor_tstr_decode(state, (&(*result).param_name)))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"type",
						tmp_str.len = sizeof("type") - 1, &tmp_str))))) &&
		   (zcbor_union_start_code(state) &&
		    (int_res =
			     ((((decode_type(state, (&(*result).param_type_type_m)))) &&
			       (((*result).param_type_choice = param_type_type_m_c), true)) ||
			      (zcbor_union_elem_code(state) &&
			       (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"values",
							     tmp_str.len = sizeof("values") - 1,
							     &tmp_str))))) &&
				(((*result).param_type_choice = param_type_values_tstr_c), true)))),
		     zcbor_union_end_code(state), int_res))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"unit",
						tmp_str.len = sizeof("unit") - 1, &tmp_str))))) &&
		   (zcbor_tstr_decode(state, (&(*result).param_unit)))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"help",
						tmp_str.len = sizeof("help") - 1, &tmp_str))))) &&
		   (zcbor_tstr_decode(state, (&(*result).param_help)))) &&
		  zcbor_present_decode(&((*result).param_min_present),
				       (zcbor_decoder_t *)decode_repeated_param_min, state,
				       (&(*result).param_min)) &&
		  zcbor_present_decode(&((*result).param_max_present),
				       (zcbor_decoder_t *)decode_repeated_param_max, state,
				       (&(*result).param_max)) &&
		  zcbor_present_decode(&((*result).param_default_present),
				       (zcbor_decoder_t *)decode_repeated_param_default, state,
				       (&(*result).param_default))) ||
		 (zcbor_list_map_end_force_decode(state), false)) &&
		zcbor_map_end_decode(state))));

	if (false) {
		/* For testing that the types of the arguments are correct.
		 * A compiler error here means a bug in zcbor.
		 */
		decode_repeated_param_min(state, (&(*result).param_min));
		decode_repeated_param_max(state, (&(*result).param_max));
		decode_repeated_param_default(state, (&(*result).param_default));
	}

	log_result(state, res, __func__);
	return res;
}

static bool decode_field(zcbor_state_t *state, struct field *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;

	bool res = ((
		(zcbor_map_start_decode(state) &&
		 (((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"name",
						 tmp_str.len = sizeof("name") - 1, &tmp_str))))) &&
		    (zcbor_tstr_decode(state, (&(*result).field_name)))) &&
		   (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"type",
						 tmp_str.len = sizeof("type") - 1, &tmp_str))))) &&
		    (decode_type(state, (&(*result).field_type)))) &&
		   (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"unit",
						 tmp_str.len = sizeof("unit") - 1, &tmp_str))))) &&
		    (zcbor_tstr_decode(state, (&(*result).field_unit)))) &&
		   (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"help",
						 tmp_str.len = sizeof("help") - 1, &tmp_str))))) &&
		    (zcbor_tstr_decode(state, (&(*result).field_help))))) ||
		  (zcbor_list_map_end_force_decode(state), false)) &&
		 zcbor_map_end_decode(state))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_method_item(zcbor_state_t *state, struct method_item *result)
{
	zcbor_log("%s\r\n", __func__);
	struct zcbor_string tmp_str;

	bool res = (((
		zcbor_map_start_decode(state) &&
		(((((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"method",
						tmp_str.len = sizeof("method") - 1, &tmp_str))))) &&
		   (zcbor_tstr_decode(state, (&(*result).method_item_method)))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"access",
						tmp_str.len = sizeof("access") - 1, &tmp_str))))) &&
		   (decode_access(state, (&(*result).method_item_access)))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"help",
						tmp_str.len = sizeof("help") - 1, &tmp_str))))) &&
		   (zcbor_tstr_decode(state, (&(*result).method_item_help)))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"params",
						tmp_str.len = sizeof("params") - 1, &tmp_str))))) &&
		   (zcbor_list_start_decode(state) &&
		    ((zcbor_multi_decode(0, 8, &(*result).method_item_params_param_m_count,
					 (zcbor_decoder_t *)decode_param, state,
					 (*&(*result).method_item_params_param_m),
					 sizeof(struct param))) ||
		     (zcbor_list_map_end_force_decode(state), false)) &&
		    zcbor_list_end_decode(state))) &&
		  (((zcbor_tstr_expect(state, ((tmp_str.value = (uint8_t *)"result",
						tmp_str.len = sizeof("result") - 1, &tmp_str))))) &&
		   (zcbor_list_start_decode(state) &&
		    ((zcbor_multi_decode(0, 8, &(*result).method_item_result_field_m_count,
					 (zcbor_decoder_t *)decode_field, state,
					 (*&(*result).method_item_result_field_m),
					 sizeof(struct field))) ||
		     (zcbor_list_map_end_force_decode(state), false)) &&
		    zcbor_list_end_decode(state)))) ||
		 (zcbor_list_map_end_force_decode(state), false)) &&
		zcbor_map_end_decode(state))));

	if (false) {
		/* For testing that the types of the arguments are correct.
		 * A compiler error here means a bug in zcbor.
		 */
		decode_param(state, (*&(*result).method_item_params_param_m));
		decode_field(state, (*&(*result).method_item_result_field_m));
	}

	log_result(state, res, __func__);
	return res;
}

static bool decode_item(zcbor_state_t *state, struct item_r *result)
{
	zcbor_log("%s\r\n", __func__);
	bool int_res;

	bool res = (((zcbor_union_start_code(state) &&
		      (int_res = ((((decode_group_item(state, (&(*result).group_item_m)))) &&
				   (((*result).item_choice = group_item_m_c), true)) ||
				  (zcbor_union_elem_code(state) &&
				   (((decode_method_item(state, (&(*result).method_item_m)))) &&
				    (((*result).item_choice = method_item_m_c), true)))),
		       zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

static bool decode_from_device(zcbor_state_t *state, struct from_device_r *result)
{
	zcbor_log("%s\r\n", __func__);
	bool int_res;

	bool res = (((
		zcbor_union_start_code(state) &&
		(int_res =
			 ((((decode_hello(state, (&(*result).from_device_hello_m)))) &&
			   (((*result).from_device_choice = from_device_hello_m_c), true)) ||
			  (zcbor_union_elem_code(state) &&
			   (((decode_result(state, (&(*result).from_device_result_m)))) &&
			    (((*result).from_device_choice = from_device_result_m_c), true))) ||
			  (zcbor_union_elem_code(state) &&
			   (((decode_error(state, (&(*result).from_device_error_m)))) &&
			    (((*result).from_device_choice = from_device_error_m_c), true))) ||
			  (zcbor_union_elem_code(state) &&
			   (((decode_description(state, (&(*result).from_device_description_m)))) &&
			    (((*result).from_device_choice = from_device_description_m_c),
			     true))) ||
			  (zcbor_union_elem_code(state) &&
			   (((decode_alive(state, NULL))) &&
			    (((*result).from_device_choice = from_device_alive_m_c), true))) ||
			  (zcbor_union_elem_code(state) &&
			   (((decode_bye(state, NULL))) &&
			    (((*result).from_device_choice = from_device_bye_m_c), true))) ||
			  (zcbor_union_elem_code(state) &&
			   (((decode_event(state, (&(*result).from_device_event_m)))) &&
			    (((*result).from_device_choice = from_device_event_m_c), true)))),
		 zcbor_union_end_code(state), int_res))));

	log_result(state, res, __func__);
	return res;
}

int cbor_decode_from_device(const uint8_t *payload, size_t payload_len,
			    struct from_device_r *result, size_t *payload_len_out)
{
	zcbor_state_t states[8];

	return zcbor_entry_function(payload, payload_len, (void *)result, payload_len_out, states,
				    (zcbor_decoder_t *)decode_from_device,
				    sizeof(states) / sizeof(zcbor_state_t), 1);
}

int cbor_decode_item(const uint8_t *payload, size_t payload_len, struct item_r *result,
		     size_t *payload_len_out)
{
	zcbor_state_t states[9];

	return zcbor_entry_function(payload, payload_len, (void *)result, payload_len_out, states,
				    (zcbor_decoder_t *)decode_item,
				    sizeof(states) / sizeof(zcbor_state_t), 1);
}
