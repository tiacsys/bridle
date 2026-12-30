/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Parameters, results and errors of methods */

#include <errno.h>
#include <math.h>
#include <string.h>

#include "client.h"
#include "services.h"

static uint8_t buffer[CONFIG_RPC_MESSAGE_SIZE];

ZTEST(rpc, test_values_without_description)
{
	static const struct arg values[] = {REAL("volume", 2.5), INTEGER("cycles", -3),
					    TEXT("label", "a b"), BOOL("dry", true), TEXT("", "")};

	open_session(&one);
	call_with(&one, "script", "start", TEXT("name", "assay"), VALUES("values", values));
	expect_result();
	zassert_str_equal(services.values, "volume=2500/1000 cycles=-3 label=a b dry=true = ");
}

ZTEST(rpc, test_too_many_values)
{
	static char names[CONFIG_RPC_VALUES_MAX + 1][4];
	static struct arg values[CONFIG_RPC_VALUES_MAX + 1];
	struct arg args[] = {TEXT("name", "assay"), VALUES("values", values)};

	ARRAY_FOR_EACH(values, i) {
		snprintk(names[i], sizeof(names[i]), "v%d", (int)i);
		values[i] = (struct arg)INTEGER(names[i], i);
	}
	open_session(&one);
	call_args(&one, "script", "start", args, 2);
	expect_error(RPC_ERROR_OUT_OF_RANGE, "values");
	zassert_true(same(&answer.from_device_error_m.error_reason,
			  "More than " STRINGIFY(CONFIG_RPC_VALUES_MAX) " values"));

	args[1].size = CONFIG_RPC_VALUES_MAX;
	call_args(&one, "script", "start", args, 2);
	expect_result();
}

ZTEST(rpc, test_wrong_values)
{
	static const struct arg twice[] = {INTEGER("a", 1), INTEGER("a", 2)};
	static const struct arg bytes[] = {BYTES("a", "x", 1)};
	static const struct arg infinite[] = {REAL("a", INFINITY)};

	open_session(&one);
	call_with(&one, "script", "start", TEXT("name", "assay"), VALUES("values", twice));
	expect_error(RPC_ERROR_BAD_PARAM, "values");
	call_with(&one, "script", "start", TEXT("name", "assay"), VALUES("values", bytes));
	expect_error(RPC_ERROR_BAD_PARAM, "values");
	call_with(&one, "script", "start", TEXT("name", "assay"), VALUES("values", infinite));
	expect_error(RPC_ERROR_BAD_PARAM, "values");
	zassert_equal(services.runs, 0);
}

/* Each entry: the parameter of types.echo, and the error or 0 */
ZTEST(rpc, test_limits)
{
	static const struct {
		struct arg arg;
		int error;
	} cases[] = {
		{INTEGER("i32", -5), 0},
		{INTEGER("i32", -6), RPC_ERROR_OUT_OF_RANGE},
		{INTEGER("i32", 5), 0},
		{INTEGER("i32", 6), RPC_ERROR_OUT_OF_RANGE},
		{INTEGER("i32", INT64_MAX), RPC_ERROR_OUT_OF_RANGE},
		{INTEGER("i32", 4294967296), RPC_ERROR_OUT_OF_RANGE},
		{REAL("i32", 1), RPC_ERROR_BAD_PARAM},
		{INTEGER("u32", 0), 0},
		{INTEGER("u32", -1), RPC_ERROR_OUT_OF_RANGE},
		{INTEGER("u32", UINT32_MAX), 0},
		{INTEGER("u32", 4294967296), RPC_ERROR_OUT_OF_RANGE},
		{INTEGER("i64", INT64_MIN), 0},
		{INTEGER("i64", INT64_MAX), 0},
		{INTEGER("f32", 2), 0},
		{REAL("f32", 2.5), 0},
		{REAL("f32", 2.51), RPC_ERROR_OUT_OF_RANGE},
		{REAL("f32", -0.01), RPC_ERROR_OUT_OF_RANGE},
		{REAL("f32", 1e300), RPC_ERROR_OUT_OF_RANGE},
		{REAL("f32", INFINITY), RPC_ERROR_OUT_OF_RANGE},
		{REAL("f32", NAN), RPC_ERROR_BAD_PARAM},
		{INTEGER("flag", 1), RPC_ERROR_BAD_PARAM},
		{TEXT("text", ""), 0},
		{TEXT("text", "12345678901234567890"), 0},
		{TEXT("text", "123456789012345678901"), RPC_ERROR_OUT_OF_RANGE},
		{TEXT("text", "a\0b"), RPC_ERROR_BAD_PARAM},
		{TEXT("text", "\xff"), RPC_ERROR_BAD_PARAM},
		{BYTES("text", "abc", 3), RPC_ERROR_BAD_PARAM},
		{TEXT("array", "1234567"), 0},
		{TEXT("array", "12345678"), RPC_ERROR_OUT_OF_RANGE},
		{BYTES("bytes", "0123456789012345678901234567890", 32), 0},
		{BYTES("bytes", "01234567890123456789012345678901", 33), RPC_ERROR_OUT_OF_RANGE},
		{TEXT("bytes", "abc"), RPC_ERROR_BAD_PARAM},
	};
	int good = 0;

	open_session(&one);
	ARRAY_FOR_EACH(cases, i) {
		call_args(&one, "types", "echo", &cases[i].arg, 1);
		if (cases[i].error == 0) {
			expect_result();
			good++;
		} else {
			expect_error((enum rpc_error)cases[i].error, cases[i].arg.name);
		}
		zassert_equal(services.runs, good, "Case %d", (int)i);
	}
}

/*
 * The limits of the heater come from a function. The client reads them as numbers with 32 bits: the
 * highest one is a little higher than 95.3, and the lowest one a little lower than 4.1.
 */
ZTEST(rpc, test_limits_from_function)
{
	static struct item_r item;
	const struct param *param = &item.method_item_m.method_item_params_param_m[0];
	const struct zcbor_string *content = &answer.from_device_description_m.description_content;
	double min;
	double max;

	open_session(&one);
	/* The group heater, and its methods off and set */
	zassert_ok(send_bytes(&one, buffer, make_describe(buffer, ++last_id, 2)));
	zassert_true(read_answer(&one, K_NO_WAIT));
	zassert_equal(answer.from_device_choice, from_device_description_m_c);
	zassert_ok(cbor_decode_item(content->value, content->len, &item, NULL));
	zassert_equal(item.item_choice, method_item_m_c);
	min = param->param_min.param_min_float;
	max = param->param_max.param_max_float;
	zassert_true(min < 4.1 && max > 95.3, "These numbers do not test the limits");

	call_with(&one, "heater", "set", REAL("target", max));
	expect_result();
	zassert_equal(services.target, 95.3f);
	call_with(&one, "heater", "set", REAL("target", 95.3));
	expect_result();
	call_with(&one, "heater", "set", REAL("target", min));
	expect_result();
	zassert_equal(services.target, 4.1f);
	call_with(&one, "heater", "set", REAL("target", 4.1));
	expect_result();

	call_with(&one, "heater", "set", REAL("target", 95.31));
	expect_error(RPC_ERROR_OUT_OF_RANGE, "target");
	call_with(&one, "heater", "set", REAL("target", 4.09));
	expect_error(RPC_ERROR_OUT_OF_RANGE, "target");
}

/* The service rounds the limits for an integer from -9.5 and -0.5 to -9 and -1. */
ZTEST(rpc, test_integer_limits_with_a_fraction)
{
	open_session(&one);
	call_with(&one, "types", "wide", INTEGER("below", -9));
	expect_result();
	call_with(&one, "types", "wide", INTEGER("below", -1));
	expect_result();
	call_with(&one, "types", "wide", INTEGER("below", -10));
	expect_error(RPC_ERROR_OUT_OF_RANGE, "below");
	call_with(&one, "types", "wide", INTEGER("below", 0));
	expect_error(RPC_ERROR_OUT_OF_RANGE, "below");
	call_with(&one, "types", "wide", INTEGER("above", 0));
	expect_error(RPC_ERROR_OUT_OF_RANGE, "above");
	call_with(&one, "types", "wide", INTEGER("above", 1));
	expect_result();
	call_with(&one, "types", "wide", INTEGER("above", 9));
	expect_result();
	call_with(&one, "types", "wide", INTEGER("above", 10));
	expect_error(RPC_ERROR_OUT_OF_RANGE, "above");
}

/* A parameter without limits, and a value of a script */
ZTEST(rpc, test_numbers_without_end)
{
	static const double wrong[] = {INFINITY, -INFINITY, 1e39, -1e39};

	open_session(&one);
	call_with(&one, "types", "wide", REAL("real", 3e38));
	expect_result();
	ARRAY_FOR_EACH(wrong, i) {
		call_with(&one, "types", "wide", REAL("real", wrong[i]));
		expect_error(RPC_ERROR_OUT_OF_RANGE, "real");
	}
	call_with(&one, "types", "wide", REAL("real", NAN));
	expect_error(RPC_ERROR_BAD_PARAM, "real");

	for (int i = 0; i < 3; i++) {
		const struct arg values[] = {REAL("volume", i == 2 ? (double)NAN : wrong[i])};

		call_with(&one, "script", "start", TEXT("name", "assay"), VALUES("values", values));
		expect_error(RPC_ERROR_BAD_PARAM, "values");
	}
}

/* A field that the method does not set is empty. It is not the one of the last call. */
ZTEST(rpc, test_fields_without_a_value)
{
	open_session(&one);
	call_with(&one, "types", "echo", INTEGER("i64", 0x0101010101010101),
		  INTEGER("u32", 0x01010101), INTEGER("i32", 1), REAL("f32", 1.0),
		  TEXT("text", "abc"), TEXT("array", "abcdefg"));
	expect_result();
	call_method(&one, "types", "wide");
	expect_result();
	zassert_equal(get_field("fault")->field_value_choice, field_value_null_m_c);
	zassert_equal(get_field("on")->field_value_choice, field_value_value_m_c);
	zassert_false(get_field("on")->field_value_value_m.value_bool);
}

/* The method ran, but the client cannot get its result. */
ZTEST(rpc, test_result_too_large)
{
	size_t size;

	open_session(&one);
	call_method(&one, "types", "large");
	expect_error(RPC_ERROR_TOO_LARGE, NULL);
	zassert_equal(services.runs, 1);

	/* The same call again gives the same error, and does not run. */
	size = make_call(buffer, last_id, "types", "large", NULL, 0);
	zassert_ok(send_bytes(&one, buffer, size));
	zassert_true(read_answer(&one, K_NO_WAIT));
	expect_error(RPC_ERROR_TOO_LARGE, NULL);
	zassert_equal(services.runs, 1);
}

/* Other ways to write a number and a text in CBOR */
ZTEST(rpc, test_other_encodings)
{
	/* [2, 1, "heater", "set", {"target": 42.0}] with 16 bits */
	static const uint8_t half[] = {0x85, 0x02, 0x01, 0x66, 'h',  'e',  'a',  't', 'e',
				       'r',  0x63, 's',  'e',  't',  0xa1, 0x66, 't', 'a',
				       'r',  'g',  'e',  't',  0xf9, 0x51, 0x40};
	/* [2, 2, "heater", "off", {}], each number and length with 8 bytes */
	static const uint8_t wide[] = {
		0x9b, 0, 0, 0, 0, 0, 0, 0, 5,                               /* list */
		0x1b, 0, 0, 0, 0, 0, 0, 0, 2,                               /* call */
		0x1b, 0, 0, 0, 0, 0, 0, 0, 2,                               /* id */
		0x7b, 0, 0, 0, 0, 0, 0, 0, 6, 'h', 'e', 'a', 't', 'e', 'r', /* group */
		0x7b, 0, 0, 0, 0, 0, 0, 0, 3, 'o', 'f', 'f',                /* method */
		0xbb, 0, 0, 0, 0, 0, 0, 0, 0,                               /* parameters */
	};
	/* The same list without a length */
	static const uint8_t open_end[] = {0x9f, 0x07, 0xff};

	open_session(&one);
	last_id = 1;
	zassert_ok(send_bytes(&one, half, sizeof(half)));
	zassert_true(read_answer(&one, K_NO_WAIT));
	expect_result();
	zassert_equal(services.target, 42.0f);

	last_id = 2;
	zassert_ok(send_bytes(&one, wide, sizeof(wide)));
	zassert_true(read_answer(&one, K_NO_WAIT));
	expect_result();

	zassert_ok(send_bytes(&one, open_end, sizeof(open_end)));
	zassert_true(read_answer(&one, K_NO_WAIT));
	expect_general_error(RPC_ERROR_MALFORMED);
}

/* A name from the client comes back in the error. It can be long, or not a text. */
ZTEST(rpc, test_names_in_errors)
{
	static char name[2 * CONFIG_RPC_ERROR_TEXT_SIZE];

	open_session(&one);
	/* The two bytes of a character are at an even place, then at an odd one. */
	for (int i = 0; i < 2; i++) {
		memset(name, 'x', i);
		for (size_t j = i; j + 2 < sizeof(name); j += 2) {
			memcpy(&name[j], "\xc2\xb5", 2);
		}
		call_method(&one, name, name);
		expect_error(RPC_ERROR_NO_METHOD, NULL);
		call_args(&one, "heater", "off", &(struct arg)BOOL(name, true), 1);
		zassert_equal(answer.from_device_choice, from_device_error_m_c);
		zassert_between_inclusive(answer.from_device_error_m.error_wrong_tstr.len, 63, 64);
	}
	call_method(&one, "\xff", "\xc2");
	expect_error(RPC_ERROR_NO_METHOD, NULL);
	call_with(&one, "heater", "off", BOOL("\xff\xc2z", true));
	expect_error(RPC_ERROR_BAD_PARAM, "??z");
}

ZTEST(rpc, test_unknown_names)
{
	open_session(&one);
	call_method(&one, "cooler", "set");
	expect_error(RPC_ERROR_NO_METHOD, NULL);
	call_method(&one, "heater", "se");
	expect_error(RPC_ERROR_NO_METHOD, NULL);
	call_method(&one, "heater", "settle");
	expect_error(RPC_ERROR_NO_METHOD, NULL);
	call_method(&one, "", "");
	expect_error(RPC_ERROR_NO_METHOD, NULL);
	call_with(&one, "heater", "set", REAL("target", 37), REAL("Target", 37));
	expect_error(RPC_ERROR_BAD_PARAM, "Target");
	call_with(&one, "heater", "set", REAL("target", 37), REAL("target", 38));
	expect_error(RPC_ERROR_BAD_PARAM, "target");
	zassert_equal(services.runs, 0);
}

ZTEST(rpc, test_error_codes_of_methods)
{
	static const struct {
		int result;
		enum rpc_error error;
	} cases[] = {
		{-EINVAL, RPC_ERROR_BAD_PARAM}, {-ERANGE, RPC_ERROR_OUT_OF_RANGE},
		{-EBUSY, RPC_ERROR_BUSY},       {-ENOENT, RPC_ERROR_NOT_FOUND},
		{-ESRCH, RPC_ERROR_NOT_FOUND},  {-EPERM, RPC_ERROR_BAD_STATE},
		{-EIO, RPC_ERROR_FAILED},       {1, RPC_ERROR_FAILED},
	};

	open_session(&one);
	ARRAY_FOR_EACH(cases, i) {
		services.off_result = cases[i].result;
		call_method(&one, "heater", "off");
		expect_error(cases[i].error, NULL);
	}
}

/* A wrong message is an error, and the session continues. */
ZTEST(rpc, test_wrong_messages)
{
#define OFF 0x66, 'h', 'e', 'a', 't', 'e', 'r', 0x63, 'o', 'f', 'f'
#define OPEN_WITH_A                                                                                \
	0x82, 0x00, 0xa3, 0x67, 'v', 'e', 'r', 's', 'i', 'o', 'n', 0x01, 0x66, 'c', 'l', 'i', 'e', \
		'n', 't', 0x61, 'x', 0x61, 'a'
#define CASE(...)                                                                                  \
	{                                                                                          \
		.size = sizeof((uint8_t[]){__VA_ARGS__}), .data = {__VA_ARGS__}                    \
	}
	static const struct {
		size_t size;
		uint8_t data[40];
	} no_messages[] = {
		/* An id with 33 bits */
		CASE(0x85, 0x02, 0x1b, 0, 0, 0, 1, 0, 0, 0, 0, OFF, 0xa0),
		/* One item too much */
		CASE(0x86, 0x02, 0x01, OFF, 0xa0, 0x00),
		/* The name of a parameter is a number */
		CASE(0x85, 0x02, 0x01, OFF, 0xa1, 0x01, 0x01),
		/*
		 * A new key with a map with 2^63 entries: this is 0 items in 64 bits. The same for
		 * 32 bits, and a list with 2^32 items.
		 */
		CASE(OPEN_WITH_A, 0xbb, 0x80, 0, 0, 0, 0, 0, 0, 0),
		CASE(OPEN_WITH_A, 0xba, 0x80, 0, 0, 0),
		CASE(OPEN_WITH_A, 0x9b, 0, 0, 0, 1, 0, 0, 0, 0),
	};
	static uint8_t wrong[CONFIG_RPC_MESSAGE_SIZE];
	const struct arg args[] = {REAL("target", 37.5)};
	size_t size;

	open_session(&one);
	size = make_call(buffer, 1, "heater", "set", args, 1);

	/* All messages that end too early */
	for (size_t i = 1; i < size; i++) {
		zassert_ok(send_bytes(&one, buffer, i));
		zassert_true(read_answer(&one, K_NO_WAIT), "%d bytes", (int)i);
		expect_general_error(RPC_ERROR_MALFORMED);
	}
	/* Too many bytes */
	memcpy(wrong, buffer, size);
	wrong[size] = 0;
	zassert_ok(send_bytes(&one, wrong, size + 1));
	zassert_true(read_answer(&one, K_NO_WAIT));
	expect_general_error(RPC_ERROR_MALFORMED);
	/* Correct CBOR that is no message */
	ARRAY_FOR_EACH(no_messages, i) {
		memcpy(wrong, no_messages[i].data, no_messages[i].size);
		zassert_ok(send_bytes(&one, wrong, no_messages[i].size));
		zassert_true(read_answer(&one, K_NO_WAIT));
		expect_general_error(RPC_ERROR_MALFORMED);
	}
	/* A message of the device, and one that does not exist */
	for (int kind = 9; kind <= 10; kind++) {
		zassert_ok(send_bytes(&one, buffer, make_short(buffer, kind)));
		zassert_true(read_answer(&one, K_NO_WAIT));
		expect_general_error(RPC_ERROR_MALFORMED);
	}
	zassert_equal(services.runs, 0);

	call_method(&one, "heater", "off");
	expect_result();
}

/* Each changed byte gives one answer or none, and never stops the service. */
ZTEST(rpc, test_damaged_messages)
{
	static const struct arg values[] = {REAL("volume", 2.5), TEXT("label", "test")};
	const struct arg args[] = {TEXT("name", "assay"), VALUES("values", values)};
	static uint8_t wrong[CONFIG_RPC_MESSAGE_SIZE];
	size_t size;

	open_session(&one);
	for (int id = 100; id < 104; id++) {
		size = make_call(buffer, id, "script", "start", args, 2);
		for (size_t i = 0; i < size; i++) {
			memcpy(wrong, buffer, size);
			wrong[i] ^= 0x15 << (id - 100);
			(void)send_bytes(&one, wrong, size);
			while (read_answer(&one, K_NO_WAIT)) {
			}
			/* The changed message can be a goodbye. */
			if (atomic_get(&one.closed)) {
				break_connection(&one);
				open_session(&one);
			}
		}
	}
	call_method(&one, "heater", "off");
	expect_result();
}
