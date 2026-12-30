/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Messages and actions in a random order. The seed is fixed, thus each run is the same. */

#include <math.h>
#include <string.h>

#include <zcbor_encode.h>

#include "client.h"
#include "services.h"

/* QEMU is slower than native_sim. */
#define MESSAGES (IS_ENABLED(CONFIG_ARCH_POSIX) ? 100000 : 2000)
#define STEPS    (IS_ENABLED(CONFIG_ARCH_POSIX) ? 10000 : 1000)

static uint8_t buffer[CONFIG_RPC_MESSAGE_SIZE];
static uint32_t seed;

static uint32_t random_below(uint32_t limit)
{
	/* xorshift32 */
	seed ^= seed << 13;
	seed ^= seed >> 17;
	seed ^= seed << 5;

	return seed % limit;
}

static void read_all(struct connection *connection)
{
	while (read_answer(connection, K_NO_WAIT)) {
	}
}

/* Send a message that can be anything, and make sure that a session exists after it. */
static void attack(const uint8_t *data, size_t size)
{
	(void)send_bytes(&one, data, size);
	read_all(&one);
	if (atomic_get(&one.closed)) {
		break_connection(&one);
		send_open(&one);
	}
}

static void check_service(void)
{
	open_session(&one);
	call_method(&one, "heater", "off");
	expect_result();
}

ZTEST(rpc, test_random_bytes)
{
	size_t size;

	seed = 1;
	open_session(&one);
	for (int i = 0; i < MESSAGES; i++) {
		size = random_below(i % 100 == 0 ? CONFIG_RPC_MESSAGE_SIZE + 1 : 24);
		for (size_t j = 0; j < size; j++) {
			buffer[j] = random_below(256);
		}
		/* Many messages start like a real one. */
		if (size > 2 && i % 2 == 0) {
			buffer[0] = 0x80 + random_below(7);
			buffer[1] = random_below(12);
		}
		attack(buffer, size);
	}
	check_service();
}

static const char *random_name(void)
{
	static const char *const names[] = {
		"heater", "script", "types",    "rpc",   "off",    "set",     "state",  "start",
		"stop",   "write",  "echo",     "large", "target", "name",    "values", "offset",
		"data",   "flag",   "i32",      "u32",   "i64",    "f32",     "text",   "array",
		"bytes",  "assay",  "\xc2\xb5", "",      "\xff",   "version", "client", "resume",
	};

	return names[random_below(ARRAY_SIZE(names))];
}

static void put_random(zcbor_state_t *state, int depth)
{
	static const double reals[] = {0, 0.5, -1e-300, 37.5, 95.3, 1e39, INFINITY, NAN};
	int count = random_below(5);
	const char *name;

	/* If the buffer is full, the message is cut. This is good for the test. */
	switch (random_below(depth < 4 ? 10 : 8)) {
	case 0:
		(void)zcbor_int64_put(state, (int64_t)random_below(10) - 5);
		break;
	case 1:
		(void)zcbor_uint64_put(state, UINT64_MAX >> random_below(64));
		break;
	case 2:
		(void)zcbor_int64_put(state, INT64_MIN >> random_below(64));
		break;
	case 3:
		(void)zcbor_float64_put(state, reals[random_below(ARRAY_SIZE(reals))]);
		break;
	case 4:
		(void)zcbor_bool_put(state, random_below(2) == 0);
		break;
	case 5:
		(void)zcbor_nil_put(state, NULL);
		break;
	case 6:
		(void)zcbor_bstr_encode_ptr(state, (const char *)buffer, random_below(40));
		break;
	case 7:
		name = random_name();
		(void)zcbor_tstr_encode_ptr(state, name, strlen(name));
		break;
	case 8:
		(void)zcbor_list_start_encode(state, count);
		for (int i = 0; i < count; i++) {
			put_random(state, depth + 1);
		}
		(void)zcbor_list_end_encode(state, count);
		break;
	default:
		(void)zcbor_map_start_encode(state, count);
		for (int i = 0; i < count; i++) {
			name = random_name();
			(void)zcbor_tstr_encode_ptr(state, name, strlen(name));
			put_random(state, depth + 1);
		}
		(void)zcbor_map_end_encode(state, count);
		break;
	}
}

/* Correct CBOR, and often a correct call with wrong parameters */
ZTEST(rpc, test_random_items)
{
	static uint8_t message[CONFIG_RPC_MESSAGE_SIZE];
	const char *name;
	int count;

	seed = 2;
	open_session(&one);
	for (int i = 0; i < MESSAGES; i++) {
		ZCBOR_STATE_E(state, 10, message, sizeof(message), 1);

		if (i % 4 == 0) {
			put_random(state, 0);
		} else {
			count = random_below(4);
			(void)zcbor_list_start_encode(state, 5);
			(void)zcbor_uint32_put(state, 2);
			(void)zcbor_uint32_put(state, i);
			for (int j = 0; j < 2; j++) {
				name = random_name();
				(void)zcbor_tstr_encode_ptr(state, name, strlen(name));
			}
			(void)zcbor_map_start_encode(state, count);
			for (int j = 0; j < count; j++) {
				name = random_name();
				(void)zcbor_tstr_encode_ptr(state, name, strlen(name));
				put_random(state, 2);
			}
			(void)zcbor_map_end_encode(state, count);
			(void)zcbor_list_end_encode(state, 5);
		}
		attack(message, state->payload - message);
	}
	zassert_true(services.runs > 0, "No message was a good call");
	check_service();
}

/* Lists in lists, and lengths that are longer than the message */
ZTEST(rpc, test_deep_and_long_items)
{
	static const uint8_t heads[] = {0x81, 0xa1, 0xc1, 0xd8, 0x9f, 0xbf, 0x5f, 0x7f};
	static const uint8_t majors[] = {0x40, 0x60, 0x80, 0xa0};
	/* [0, {"version": 1, "client": "x", "new": ... */
	static const uint8_t start[] = {0x82, 0x00, 0xa3, 0x67, 'v', 'e', 'r', 's', 'i',
					'o',  'n',  0x01, 0x66, 'c', 'l', 'i', 'e', 'n',
					't',  0x61, 'x',  0x63, 'n', 'e', 'w'};

	open_session(&one);
	ARRAY_FOR_EACH(heads, i) {
		memset(buffer, heads[i], sizeof(buffer));
		zassert_ok(send_bytes(&one, buffer, sizeof(buffer)));
		zassert_true(read_answer(&one, K_NO_WAIT));
		expect_general_error(RPC_ERROR_MALFORMED);
		/* In a key that the device skips */
		memcpy(buffer, start, sizeof(start));
		zassert_ok(send_bytes(&one, buffer, sizeof(buffer)));
		zassert_true(read_answer(&one, K_NO_WAIT));
		expect_general_error(RPC_ERROR_MALFORMED);
	}
	ARRAY_FOR_EACH(majors, i) {
		for (int size = 1; size <= 8; size *= 2) {
			memset(buffer, 0xff, sizeof(buffer));
			buffer[0] = majors[i] | (24 + LOG2(size));
			zassert_ok(send_bytes(&one, buffer, 32));
			zassert_true(read_answer(&one, K_NO_WAIT));
			expect_general_error(RPC_ERROR_MALFORMED);
		}
	}

	/* The start has 2 levels. In total, 8 are allowed. */
	for (int levels = 6; levels <= 7; levels++) {
		memcpy(buffer, start, sizeof(start));
		memset(&buffer[sizeof(start)], 0x81, levels);
		buffer[sizeof(start) + levels] = 0xf6;
		zassert_ok(send_bytes(&one, buffer, sizeof(start) + levels + 1));
		zassert_true(read_answer(&one, K_NO_WAIT));
		if (levels == 6) {
			zassert_equal(answer.from_device_choice, from_device_hello_m_c);
		} else {
			expect_general_error(RPC_ERROR_MALFORMED);
		}
	}
}

/* ---- Two clients that open, call, break and leave ---- */

/* What must be true for the device */
static struct {
	/* The connection with the session, or NULL */
	struct connection *holder;
	struct session session;
	/* New sessions since the start of the test */
	int sessions;
	int runs;
	uint32_t id;
	/* The last call of the session */
	bool has_answer;
	uint32_t answer_id;
} model;

static bool is_holder(struct connection *connection)
{
	return model.holder == connection && !atomic_get(&connection->closed);
}

static void step_open(struct connection *connection, const struct session *resume)
{
	int lost = atomic_get(&lost_count) + atomic_get(&bye_count);
	int rc = send_bytes(connection, buffer, make_open(buffer, 1, resume));

	zassert_true(read_answer(connection, K_NO_WAIT));
	if (answer.from_device_choice != from_device_hello_m_c) {
		zassert_equal(rc, -ENOTCONN);
		expect_general_error(RPC_ERROR_REFUSED);
		return;
	}
	zassert_ok(rc);
	model.holder = connection;
	if (answer.from_device_hello_m.map_resumed) {
		zassert_not_null(resume);
		zassert_equal(lost, atomic_get(&lost_count) + atomic_get(&bye_count));
	} else {
		model.sessions++;
		model.has_answer = false;
		model.session = answer.from_device_hello_m.map_session;
	}
}

static void step_call(struct connection *connection)
{
	bool holder = is_holder(connection);

	/* Some calls are the last one again. In a new session, there is no last one. */
	if (random_below(3) > 0) {
		model.id++;
	}
	if (holder && !(model.has_answer && model.answer_id == model.id)) {
		model.runs++;
		model.has_answer = true;
		model.answer_id = model.id;
	}
	(void)send_bytes(connection, buffer, make_call(buffer, model.id, "heater", "off", NULL, 0));
	if (holder && !connection->broken) {
		zassert_true(read_answer(connection, K_NO_WAIT));
		last_id = model.id;
		expect_result();
	}
}

ZTEST(rpc, test_random_sessions)
{
	struct connection *connection;
	int ends;

	seed = 3;
	memset(&model, 0, sizeof(model));
	for (int i = 0; i < STEPS; i++) {
		connection = random_below(2) == 0 ? &one : &two;
		switch (random_below(8)) {
		case 0:
			step_open(connection, NULL);
			break;
		case 1:
		case 2:
			step_open(connection, &model.session);
			break;
		case 3:
			connection->broken = is_holder(connection);
			step_call(connection);
			break;
		case 4:
			step_call(connection);
			break;
		case 5:
			k_msleep(random_below(LOST_MS * 5 / 4));
			break;
		case 6:
			if (random_below(4) == 0) {
				(void)send_bytes(connection, buffer, make_short(buffer, BYE));
			}
			break;
		default:
			if (model.holder == connection) {
				model.holder = NULL;
			}
			break_connection(connection);
			break;
		}

		read_all(connection);
		if (atomic_get(&one.closed)) {
			break_connection(&one);
			model.holder = model.holder == &one ? NULL : model.holder;
		}
		if (atomic_get(&two.closed)) {
			break_connection(&two);
			model.holder = model.holder == &two ? NULL : model.holder;
		}

		/* Each session has exactly one end, and each call runs exactly once. */
		ends = atomic_get(&lost_count) + atomic_get(&bye_count);
		zassert_between_inclusive(model.sessions - ends, 0, 1, "Step %d", i);
		zassert_equal(services.runs, model.runs, "Step %d: %d runs, not %d", i,
			      services.runs, model.runs);
	}
	zassert_true(model.sessions > 10 && model.runs > 10 && atomic_get(&bye_count) > 0);
}
