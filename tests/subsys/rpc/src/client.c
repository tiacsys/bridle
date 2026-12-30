/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <ctype.h>
#include <string.h>

#include <zephyr/sys/util.h>
#include <zephyr/sys/util_utf8.h>

#include <zcbor_encode.h>

#include "client.h"

struct packet raw;
struct from_device_r answer;
uint32_t last_id;

/* ---- The transport ---- */

static int copy_message(struct rpc_link *link, const uint8_t *message, size_t size)
{
	struct connection *connection = CONTAINER_OF(link, struct connection, link);
	struct packet *packet =
		&connection->inbox[(connection->first + connection->count) % INBOX_COUNT];

	if (connection->broken) {
		return -EPIPE;
	}
	zassert_true(connection->count < INBOX_COUNT, "The test did not read the messages");
	zassert_true(size <= sizeof(packet->data));
	memcpy(packet->data, message, size);
	packet->size = size;
	connection->count++;
	k_sem_give(&connection->ready);

	return 0;
}

static void close_connection(struct rpc_link *link)
{
	struct connection *connection = CONTAINER_OF(link, struct connection, link);

	atomic_set(&connection->closed, 1);
}

static const struct rpc_transport transport = {
	.send = copy_message,
	.close = close_connection,
};

struct connection one = {.link.transport = &transport};
struct connection two = {.link.transport = &transport};

int send_bytes(struct connection *connection, const uint8_t *data, size_t size)
{
	/* The service changes the buffer. */
	static uint8_t buffers[2][CONFIG_RPC_MESSAGE_SIZE];
	uint8_t *buffer = buffers[connection == &one ? 0 : 1];

	memcpy(buffer, data, size);

	return rpc_link_receive(&connection->link, buffer, size);
}

/* The decoder does not look at the characters. */
static void check_utf8(const struct zcbor_string *text)
{
	static char copy[CONFIG_RPC_ERROR_TEXT_SIZE + 1];

	zassert_true(text->len < sizeof(copy));
	memcpy(copy, text->value, text->len);
	copy[text->len] = '\0';
	zassert_true(utf8_count_chars(copy) >= 0, "A text is not in UTF-8");
}

bool read_answer(struct connection *connection, k_timeout_t timeout)
{
	size_t used = 0;

	if (k_sem_take(&connection->ready, timeout) != 0) {
		return false;
	}
	raw = connection->inbox[connection->first];
	connection->first = (connection->first + 1) % INBOX_COUNT;
	connection->count--;

	zassert_ok(cbor_decode_from_device(raw.data, raw.size, &answer, &used),
		   "A message does not match the schema");
	zassert_equal(used, raw.size);
	if (answer.from_device_choice == from_device_error_m_c) {
		check_utf8(&answer.from_device_error_m.error_reason);
		if (answer.from_device_error_m.error_wrong_choice == error_wrong_tstr_c) {
			check_utf8(&answer.from_device_error_m.error_wrong_tstr);
		}
	}

	return true;
}

void break_connection(struct connection *connection)
{
	rpc_link_closed(&connection->link);
	connection->broken = false;
	connection->first = 0;
	connection->count = 0;
	k_sem_init(&connection->ready, 0, INBOX_COUNT);
	atomic_clear(&connection->closed);
}

/* ---- Messages to the device ---- */

/* Levels of lists and maps: the message, the parameters, the values */
#define DEPTH 3

static bool put_text(zcbor_state_t *state, const char *text)
{
	return zcbor_tstr_encode_ptr(state, text, strlen(text));
}

static bool put_args(zcbor_state_t *state, const struct arg *args, size_t count);

static bool put_arg(zcbor_state_t *state, const struct arg *arg)
{
	switch (arg->type) {
	case ARG_BOOL:
		return zcbor_bool_put(state, arg->boolean);
	case ARG_INTEGER:
		return zcbor_int64_put(state, arg->integer);
	case ARG_REAL:
		return zcbor_float64_put(state, arg->real);
	case ARG_TEXT:
		return zcbor_tstr_encode_ptr(state, arg->data, arg->size);
	case ARG_BYTES:
		return zcbor_bstr_encode_ptr(state, arg->data, arg->size);
	case ARG_VALUES:
		return put_args(state, arg->data, arg->size);
	}

	return false;
}

static bool put_args(zcbor_state_t *state, const struct arg *args, size_t count)
{
	bool ok = zcbor_map_start_encode(state, count);

	for (size_t i = 0; ok && i < count; i++) {
		ok = put_text(state, args[i].name) && put_arg(state, &args[i]);
	}

	return ok && zcbor_map_end_encode(state, count);
}

size_t make_open(uint8_t *buffer, uint32_t version, const struct session *resume)
{
	bool ok;

	ZCBOR_STATE_E(state, DEPTH, buffer, CONFIG_RPC_MESSAGE_SIZE, 1);

	ok = zcbor_list_start_encode(state, 2) && zcbor_uint32_put(state, 0) &&
	     zcbor_map_start_encode(state, 3) && put_text(state, "version") &&
	     zcbor_uint32_put(state, version) && put_text(state, "client") &&
	     put_text(state, "example");
	if (resume != NULL) {
		ok = ok && put_text(state, "resume") && zcbor_list_start_encode(state, 2) &&
		     zcbor_uint64_put(state, resume->session_boot) &&
		     zcbor_uint64_put(state, resume->session_count) &&
		     zcbor_list_end_encode(state, 2);
	}
	zassert_true(ok && zcbor_map_end_encode(state, 3) && zcbor_list_end_encode(state, 2));

	return state->payload - buffer;
}

size_t make_call(uint8_t *buffer, uint32_t id, const char *group, const char *method,
		 const struct arg *args, size_t count)
{
	ZCBOR_STATE_E(state, DEPTH, buffer, CONFIG_RPC_MESSAGE_SIZE, 1);

	zassert_true(zcbor_list_start_encode(state, 5) && zcbor_uint32_put(state, 2) &&
		     zcbor_uint32_put(state, id) && put_text(state, group) &&
		     put_text(state, method) && put_args(state, args, count) &&
		     zcbor_list_end_encode(state, 5));

	return state->payload - buffer;
}

size_t make_describe(uint8_t *buffer, uint32_t id, uint32_t index)
{
	ZCBOR_STATE_E(state, DEPTH, buffer, CONFIG_RPC_MESSAGE_SIZE, 1);

	zassert_true(zcbor_list_start_encode(state, 3) && zcbor_uint32_put(state, 5) &&
		     zcbor_uint32_put(state, id) && zcbor_uint32_put(state, index) &&
		     zcbor_list_end_encode(state, 3));

	return state->payload - buffer;
}

size_t make_short(uint8_t *buffer, uint32_t kind)
{
	ZCBOR_STATE_E(state, DEPTH, buffer, CONFIG_RPC_MESSAGE_SIZE, 1);

	zassert_true(zcbor_list_start_encode(state, 1) && zcbor_uint32_put(state, kind) &&
		     zcbor_list_end_encode(state, 1));

	return state->payload - buffer;
}

/* ---- Questions and answers ---- */

static uint8_t message[CONFIG_RPC_MESSAGE_SIZE];

static void ask(struct connection *connection, size_t size)
{
	zassert_ok(send_bytes(connection, message, size));
	zassert_true(read_answer(connection, K_NO_WAIT), "There is no answer");
}

void send_open(struct connection *connection)
{
	ask(connection, make_open(message, 1, NULL));
}

void open_session(struct connection *connection)
{
	ask(connection, make_open(message, 1, NULL));
	zassert_equal(answer.from_device_choice, from_device_hello_m_c);
	zassert_false(answer.from_device_hello_m.map_resumed);
	last_id = 0;
}

void resume_session(struct connection *connection, const struct session *session)
{
	/* The session can be a part of the last answer. */
	struct session copy = *session;

	ask(connection, make_open(message, 1, &copy));
	zassert_equal(answer.from_device_choice, from_device_hello_m_c);
}

void send_alive(struct connection *connection)
{
	ask(connection, make_short(message, ALIVE));
	zassert_equal(answer.from_device_choice, from_device_alive_m_c);
}

void call_args(struct connection *connection, const char *group, const char *method,
	       const struct arg *args, size_t count)
{
	ask(connection, make_call(message, ++last_id, group, method, args, count));
}

void expect_result(void)
{
	zassert_equal(answer.from_device_choice, from_device_result_m_c, "This is not a result");
	zassert_equal(answer.from_device_result_m.result_id, last_id);
}

void expect_error(enum rpc_error code, const char *wrong)
{
	const struct error *error = &answer.from_device_error_m;

	zassert_equal(answer.from_device_choice, from_device_error_m_c, "This is not an error");
	zassert_equal((int)error->error_code.error_code_choice, (int)code, "Error %d, not %d",
		      (int)error->error_code.error_code_choice, (int)code);
	zassert_equal(error->error_id_choice, error_id_u32_m_c);
	zassert_equal(error->error_id_u32_m, last_id);
	zassert_true(error->error_reason.len > 0);
	if (wrong == NULL) {
		zassert_equal(error->error_wrong_choice, error_wrong_null_m_c);
	} else {
		zassert_equal(error->error_wrong_choice, error_wrong_tstr_c);
		zassert_true(same(&error->error_wrong_tstr, wrong));
	}
}

void expect_general_error(enum rpc_error code)
{
	const struct error *error = &answer.from_device_error_m;

	zassert_equal(answer.from_device_choice, from_device_error_m_c, "This is not an error");
	zassert_equal((int)error->error_code.error_code_choice, (int)code, "Error %d, not %d",
		      (int)error->error_code.error_code_choice, (int)code);
	zassert_equal(error->error_id_choice, error_id_null_m_c);
	zassert_true(error->error_reason.len > 0);
}

const struct field_value_r *get_field(const char *name)
{
	const struct fields *fields = &answer.from_device_result_m.result_fields_m;

	expect_result();
	for (size_t i = 0; i < fields->fields_field_value_m_count; i++) {
		if (same(&fields->fields_field_value_m[i].fields_field_value_m_key, name)) {
			return &fields->fields_field_value_m[i].fields_field_value_m;
		}
	}
	zassert_unreachable("The result has no field %s", name);

	return NULL;
}

bool same(const struct zcbor_string *string, const char *text)
{
	return string->len == strlen(text) && memcmp(string->value, text, string->len) == 0;
}

/* ---- Examples ---- */

static const char examples[] = {
#include "messages.txt.inc"
	0x00,
};

/* Copy a word of a line. Return the place after it. */
static size_t get_word(size_t position, char *word, size_t size)
{
	size_t length = strcspn(&examples[position], "\n ");

	zassert_true(length < size);
	memcpy(word, &examples[position], length);
	word[length] = '\0';

	return position + length + 1;
}

bool next_example(size_t *position, struct example *example)
{
	char word[8];
	size_t length;

	while (examples[*position] == '#' || examples[*position] == '\n') {
		*position += strcspn(&examples[*position], "\n") + 1;
	}
	if (examples[*position] == '\0') {
		return false;
	}

	*position = get_word(*position, word, sizeof(word));
	example->dialog = strcmp(word, "dialog") == 0;
	*position = get_word(*position, word, sizeof(word));
	example->to_device = word[0] == '>';
	*position = get_word(*position, example->name, sizeof(example->name));

	length = strcspn(&examples[*position], "\n");
	example->packet.size = hex2bin(&examples[*position], length, example->packet.data,
				       sizeof(example->packet.data));
	zassert_equal(example->packet.size, length / 2);
	*position += length + 1;

	return true;
}

void find_example(const char *name, struct example *example)
{
	size_t position = 0;

	while (next_example(&position, example)) {
		if (strcmp(example->name, name) == 0) {
			return;
		}
	}
	zassert_unreachable("There is no example %s", name);
}

/* ---- The suite ---- */

atomic_t lost_count;
atomic_t bye_count;
k_tid_t listener_thread;
void (*listener_hook)(void);

static void session_ended(enum rpc_end end)
{
	listener_thread = k_current_get();
	atomic_inc(end == RPC_END_LOST ? &lost_count : &bye_count);
	if (listener_hook != NULL) {
		listener_hook();
	}
}

RPC_LISTENER_DEFINE(test_listener, session_ended);
