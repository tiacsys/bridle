/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* A client that knows nothing reads the description. test_dialog compares its content. */

#include <string.h>

#include <zephyr/sys/crc.h>

#include "client.h"
#include "services.h"

static uint8_t buffer[CONFIG_RPC_MESSAGE_SIZE];

static void describe(uint32_t index)
{
	zassert_ok(send_bytes(&one, buffer, make_describe(buffer, ++last_id, index)));
	zassert_true(read_answer(&one, K_NO_WAIT));
}

ZTEST(rpc, test_checksum_of_the_description)
{
	static struct item_r item;
	uint32_t checksum;
	uint32_t items;
	uint32_t crc = 0;
	int groups = 0;
	int missing = 0;

	open_session(&one);
	checksum = answer.from_device_hello_m.map_checksum;
	items = answer.from_device_hello_m.map_items;
	zassert_true(items > 0);

	for (uint32_t i = 0; i < items; i++) {
		const struct zcbor_string *content =
			&answer.from_device_description_m.description_content;

		describe(i);
		if (answer.from_device_choice == from_device_error_m_c) {
			/* types.wide. It adds nothing to the checksum. */
			expect_error(RPC_ERROR_TOO_LARGE, NULL);
			missing++;
			continue;
		}
		zassert_equal(answer.from_device_choice, from_device_description_m_c);
		zassert_equal(answer.from_device_description_m.description_id, last_id);
		zassert_ok(cbor_decode_item(content->value, content->len, &item, NULL));
		crc = crc32_ieee_update(crc, content->value, content->len);
		groups += item.item_choice == group_item_m_c ? 1 : 0;
		zassert_true(groups > 0, "The first item is a group");
	}
	zassert_equal(crc, checksum);
	zassert_equal(groups, 3);
	zassert_equal(missing, 1);

	describe(items);
	expect_error(RPC_ERROR_NOT_FOUND, NULL);
	describe(UINT32_MAX);
	expect_error(RPC_ERROR_NOT_FOUND, NULL);

	/* The next session gets the same one. */
	open_session(&one);
	zassert_equal(answer.from_device_hello_m.map_checksum, checksum);
	zassert_equal(services.runs, 0);
}
