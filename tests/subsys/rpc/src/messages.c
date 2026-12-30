/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* The examples in messages.txt. Programs on a PC can use the same bytes in their tests. */

#include <string.h>

#include <bridle/boot_number.h>

#include "client.h"
#include "services.h"

static struct example example;

/* The decoder of the client understands all examples. */
ZTEST(rpc, test_examples_match_the_decoder)
{
	static struct item_r item;
	size_t position = 0;
	size_t used;
	int count = 0;

	while (next_example(&position, &example)) {
		if (example.to_device) {
			continue;
		}
		zassert_ok(cbor_decode_from_device(example.packet.data, example.packet.size,
						   &answer, &used),
			   "%s", example.name);
		zassert_equal(used, example.packet.size, "%s", example.name);
		if (answer.from_device_choice == from_device_description_m_c) {
			const struct zcbor_string *content =
				&answer.from_device_description_m.description_content;

			zassert_ok(cbor_decode_item(content->value, content->len, &item, &used),
				   "%s", example.name);
			zassert_equal(used, content->len, "%s", example.name);
		}
		count++;
	}
	zassert_true(count > 40);
}

static void expect_example(const char *name, const uint8_t *data, size_t size)
{
	find_example(name, &example);
	zassert_equal(size, example.packet.size, "%s", name);
	zassert_mem_equal(data, example.packet.data, size, "%s", name);
}

/* The client of the tests makes the same bytes. */
ZTEST(rpc, test_examples_match_the_client)
{
	static const struct arg values[] = {REAL("volume", 2.5), INTEGER("cycles", 3),
					    TEXT("label", "test"), BOOL("dry", true)};
	const struct arg start[] = {TEXT("name", "assay"), VALUES("values", values)};
	const struct arg target[] = {REAL("target", 37.5)};
	const struct arg part[] = {INTEGER("offset", 0), BYTES("data", "function main()\n", 16)};
	static uint8_t buffer[CONFIG_RPC_MESSAGE_SIZE];

	expect_example("open", buffer, make_open(buffer, 1, NULL));
	expect_example("describe_1", buffer, make_describe(buffer, 2, 1));
	expect_example("alive", buffer, make_short(buffer, ALIVE));
	expect_example("bye", buffer, make_short(buffer, BYE));
	expect_example("set_float64", buffer, make_call(buffer, 14, "heater", "set", target, 1));
	expect_example("start", buffer, make_call(buffer, 21, "script", "start", start, 2));
	expect_example("write", buffer, make_call(buffer, 23, "script", "write", part, 2));
}

static void compare_hello(void)
{
	static struct from_device_r expected;
	const struct hello *hello = &answer.from_device_hello_m;
	const struct hello *other = &expected.from_device_hello_m;

	zassert_ok(
		cbor_decode_from_device(example.packet.data, example.packet.size, &expected, NULL));
	zassert_equal(answer.from_device_choice, from_device_hello_m_c);
	zassert_equal(hello->map_session.session_boot, boot_number_get());
	zassert_true(same(&hello->map_device, CONFIG_RPC_DEVICE_NAME));
	zassert_equal(hello->map_checksum, other->map_checksum);
	zassert_equal(hello->map_items, other->map_items);
	zassert_equal(hello->map_size, other->map_size);
	zassert_equal(hello->map_interval, other->map_interval);
	zassert_equal(hello->map_missed, other->map_missed);
	zassert_equal(hello->map_claim_choice, map_claim_null_m_c);
}

/* The texts of an error can change. */
static void compare_error(void)
{
	static struct from_device_r expected;
	const struct error *other = &expected.from_device_error_m;
	static char wrong[32];
	const char *name = NULL;

	zassert_ok(
		cbor_decode_from_device(example.packet.data, example.packet.size, &expected, NULL));
	if (other->error_wrong_choice == error_wrong_tstr_c) {
		zassert_true(other->error_wrong_tstr.len < sizeof(wrong));
		memset(wrong, 0, sizeof(wrong));
		memcpy(wrong, other->error_wrong_tstr.value, other->error_wrong_tstr.len);
		name = wrong;
	}
	last_id = other->error_id_u32_m;
	expect_error((enum rpc_error)other->error_code.error_code_choice, name);
}

/* The device answers as in the examples. This includes the complete description. */
ZTEST(rpc, test_dialog)
{
	size_t position = 0;

	while (next_example(&position, &example)) {
		if (!example.dialog) {
			continue;
		}
		if (example.to_device) {
			/* The service closes the connection after the last message. */
			zassert_equal(send_bytes(&one, example.packet.data, example.packet.size),
				      strcmp(example.name, "bye") == 0 ? -ENOTCONN : 0, "%s",
				      example.name);
			continue;
		}

		if (strcmp(example.name, "claim_taken") == 0) {
			rpc_claim_take(script_claim, "script %s, run %d", "assay", 3);
		} else if (strcmp(example.name, "claim_released") == 0) {
			rpc_claim_release(script_claim);
		}
		zassert_true(read_answer(&one, SOON), "%s", example.name);
		if (strcmp(example.name, "hello") == 0) {
			compare_hello();
		} else if (answer.from_device_choice == from_device_error_m_c) {
			compare_error();
		} else {
			zassert_equal(raw.size, example.packet.size, "%s", example.name);
			zassert_mem_equal(raw.data, example.packet.data, raw.size, "%s",
					  example.name);
		}
	}
	zassert_str_equal(services.values, "");
	zassert_equal(services.written, 16);
}
