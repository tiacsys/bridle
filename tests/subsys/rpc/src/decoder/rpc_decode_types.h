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

#ifndef RPC_DECODE_TYPES_H__
#define RPC_DECODE_TYPES_H__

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

struct map_app {
	struct zcbor_string map_app;
};

struct session {
	uint64_t session_boot;
	uint64_t session_count;
};

struct claim {
	struct zcbor_string claim_reason;
	union {
		struct zcbor_string claim_free_tstr;
	};
	enum {
		claim_free_tstr_c,
		claim_free_null_m_c,
	} claim_free_choice;
};

struct hello {
	struct zcbor_string map_device;
	struct map_app map_app;
	bool map_app_present;
	struct session map_session;
	bool map_resumed;
	uint64_t map_checksum;
	uint64_t map_items;
	uint64_t map_size;
	uint64_t map_interval;
	uint64_t map_missed;
	union {
		struct claim map_claim_claim_m;
	};
	enum {
		map_claim_claim_m_c,
		map_claim_null_m_c,
	} map_claim_choice;
};

struct value_r {
	union {
		bool value_bool;
		int64_t value_int;
		double value_float;
		struct zcbor_string value_tstr;
	};
	enum {
		value_bool_c,
		value_int_c,
		value_float_c,
		value_tstr_c,
	} value_choice;
};

struct field_value_r {
	union {
		struct value_r field_value_value_m;
		struct zcbor_string field_value_bstr;
	};
	enum {
		field_value_value_m_c,
		field_value_bstr_c,
		field_value_null_m_c,
	} field_value_choice;
};

struct fields_field_value_m {
	struct zcbor_string fields_field_value_m_key;
	struct field_value_r fields_field_value_m;
};

struct fields {
	struct fields_field_value_m fields_field_value_m[8];
	size_t fields_field_value_m_count;
};

struct result {
	uint64_t result_id;
	struct fields result_fields_m;
};

struct error_code_r {
	enum {
		error_code_malformed_m_c = 1,
		error_code_version_m_c = 2,
		error_code_refused_m_c = 3,
		error_code_closed_m_c = 4,
		error_code_no_method_m_c = 5,
		error_code_bad_param_m_c = 6,
		error_code_out_of_range_m_c = 7,
		error_code_busy_m_c = 8,
		error_code_not_found_m_c = 9,
		error_code_bad_state_m_c = 10,
		error_code_failed_m_c = 11,
		error_code_too_large_m_c = 12,
	} error_code_choice;
};

struct error {
	union {
		uint64_t error_id_u32_m;
	};
	enum {
		error_id_u32_m_c,
		error_id_null_m_c,
	} error_id_choice;
	struct error_code_r error_code;
	struct zcbor_string error_reason;
	union {
		struct zcbor_string error_wrong_tstr;
	};
	enum {
		error_wrong_tstr_c,
		error_wrong_null_m_c,
	} error_wrong_choice;
};

struct description {
	uint64_t description_id;
	struct zcbor_string description_content;
};

struct claim_event {
	union {
		struct claim claim_event_current_claim_m;
	};
	enum {
		claim_event_current_claim_m_c,
		claim_event_current_null_m_c,
	} claim_event_current_choice;
};

struct other_event {
	struct zcbor_string other_event_group;
	struct zcbor_string other_event_name;
	struct fields other_event_fields_m;
};

struct event_r {
	union {
		struct claim_event claim_event_m;
		struct other_event other_event_m;
	};
	enum {
		claim_event_m_c,
		other_event_m_c,
	} event_choice;
};

struct from_device_r {
	union {
		struct hello from_device_hello_m;
		struct result from_device_result_m;
		struct error from_device_error_m;
		struct description from_device_description_m;
		struct event_r from_device_event_m;
	};
	enum {
		from_device_hello_m_c,
		from_device_result_m_c,
		from_device_error_m_c,
		from_device_description_m_c,
		from_device_alive_m_c,
		from_device_bye_m_c,
		from_device_event_m_c,
	} from_device_choice;
};

struct group_item {
	struct zcbor_string group_item_group;
	struct zcbor_string group_item_help;
};

struct access_r {
	enum {
		access_reads_tstr_c,
		access_controls_tstr_c,
		access_always_tstr_c,
	} access_choice;
};

struct type_r {
	enum {
		type_bool_tstr_c,
		type_i32_tstr_c,
		type_u32_tstr_c,
		type_i64_tstr_c,
		type_f32_tstr_c,
		type_text_tstr_c,
		type_bytes_tstr_c,
	} type_choice;
};

struct param_min_r {
	union {
		int64_t param_min_int;
		double param_min_float;
	};
	enum {
		param_min_int_c,
		param_min_float_c,
	} param_min_choice;
};

struct param_max_r {
	union {
		int64_t param_max_int;
		double param_max_float;
	};
	enum {
		param_max_int_c,
		param_max_float_c,
	} param_max_choice;
};

struct values_value_m {
	struct zcbor_string values_value_m_key;
	struct value_r values_value_m;
};

struct values {
	struct values_value_m values_value_m[8];
	size_t values_value_m_count;
};

struct param_value_r {
	union {
		struct value_r param_value_value_m;
		struct zcbor_string param_value_bstr;
		struct values param_value_values_m;
	};
	enum {
		param_value_value_m_c,
		param_value_bstr_c,
		param_value_values_m_c,
	} param_value_choice;
};

struct param_default {
	struct param_value_r param_default;
};

struct param {
	struct zcbor_string param_name;
	union {
		struct type_r param_type_type_m;
	};
	enum {
		param_type_type_m_c,
		param_type_values_tstr_c,
	} param_type_choice;
	struct zcbor_string param_unit;
	struct zcbor_string param_help;
	struct param_min_r param_min;
	bool param_min_present;
	struct param_max_r param_max;
	bool param_max_present;
	struct param_default param_default;
	bool param_default_present;
};

struct field {
	struct zcbor_string field_name;
	struct type_r field_type;
	struct zcbor_string field_unit;
	struct zcbor_string field_help;
};

struct method_item {
	struct zcbor_string method_item_method;
	struct access_r method_item_access;
	struct zcbor_string method_item_help;
	struct param method_item_params_param_m[8];
	size_t method_item_params_param_m_count;
	struct field method_item_result_field_m[8];
	size_t method_item_result_field_m_count;
};

struct item_r {
	union {
		struct group_item group_item_m;
		struct method_item method_item_m;
	};
	enum {
		group_item_m_c,
		method_item_m_c,
	} item_choice;
};

#ifdef __cplusplus
}
#endif

#endif /* RPC_DECODE_TYPES_H__ */
