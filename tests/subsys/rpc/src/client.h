/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * A small client. It makes messages with zcbor, and reads the answers with a decoder that zcbor
 * made from the schema. Its transport only copies the messages.
 */

#ifndef TESTS_SUBSYS_RPC_CLIENT_H_
#define TESTS_SUBSYS_RPC_CLIENT_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <zephyr/kernel.h>
#include <zephyr/ztest.h>

#include <bridle/rpc/rpc.h>
#include <bridle/rpc/transport.h>

#include <rpc_decode.h>

/* The client is lost after this time in milliseconds. */
#define LOST_MS (CONFIG_RPC_ALIVE_INTERVAL_MS * CONFIG_RPC_ALIVE_MISSED)

/* How long a test waits for something that must happen, also on a slow computer */
#define SOON K_MSEC(LOST_MS / 3)

#define INBOX_COUNT 4

struct packet {
	size_t size;
	uint8_t data[CONFIG_RPC_MESSAGE_SIZE];
};

/* A connection of the client */
struct connection {
	struct rpc_link link;
	/* The messages of the device that the test did not read yet */
	struct packet inbox[INBOX_COUNT];
	struct k_sem ready;
	unsigned int first;
	unsigned int count;
	/* The service closed the connection. */
	atomic_t closed;
	/* The next message of the device gives an error. */
	bool broken;
};

extern struct connection one;
extern struct connection two;

/* The last message that the client read: the bytes, and what the decoder made of them */
extern struct packet raw;
extern struct from_device_r answer;

/* The id of the last call or describe */
extern uint32_t last_id;

/* How the sessions ended, and the thread of the listener */
extern atomic_t lost_count;
extern atomic_t bye_count;
extern k_tid_t listener_thread;
/* The listener calls this function, if there is one. */
extern void (*listener_hook)(void);

/* Claims of the groups script and heater, and of a service without a group */
extern struct rpc_claim *const script_claim;
extern struct rpc_claim *const heater_claim;
/* A second claim of the group script */
extern struct rpc_claim *const start_claim;
extern struct rpc_claim *const free_claim;

/* The parameters of a call */
struct arg {
	const char *name;
	enum {
		ARG_BOOL,
		ARG_INTEGER,
		ARG_REAL,
		ARG_TEXT,
		ARG_BYTES,
		ARG_VALUES,
	} type;
	bool boolean;
	int64_t integer;
	double real;
	/* A text has an explicit length, so that it can contain a zero. */
	const void *data;
	/* Number of bytes or of values */
	size_t size;
};

#define BOOL(_name, _value)    {.name = _name, .type = ARG_BOOL, .boolean = _value}
#define INTEGER(_name, _value) {.name = _name, .type = ARG_INTEGER, .integer = _value}
#define REAL(_name, _value)    {.name = _name, .type = ARG_REAL, .real = _value}
#define TEXT(_name, _value)                                                                        \
	{.name = _name, .type = ARG_TEXT, .data = _value, .size = sizeof(_value) - 1}
#define BYTES(_name, _data, _size) {.name = _name, .type = ARG_BYTES, .data = _data, .size = _size}
#define VALUES(_name, _values)                                                                     \
	{.name = _name, .type = ARG_VALUES, .data = _values, .size = ARRAY_SIZE(_values)}

/* Make a message. Return its size. */
size_t make_open(uint8_t *buffer, uint32_t version, const struct session *resume);
size_t make_call(uint8_t *buffer, uint32_t id, const char *group, const char *method,
		 const struct arg *args, size_t count);
size_t make_describe(uint8_t *buffer, uint32_t id, uint32_t index);
size_t make_short(uint8_t *buffer, uint32_t kind);

/* The kinds for make_short() */
#define ALIVE 7
#define BYE   8

/* Send bytes. Return the result of rpc_link_receive(). */
int send_bytes(struct connection *connection, const uint8_t *data, size_t size);

/* Read the next message and compare it with the schema. Return false if there is none. */
bool read_answer(struct connection *connection, k_timeout_t timeout);

/* Send a message and read the answer. */
void open_session(struct connection *connection);
/* The same without a check of the answer */
void send_open(struct connection *connection);
void resume_session(struct connection *connection, const struct session *session);
void send_alive(struct connection *connection);

/* Make a call with a new id, send it, and read the answer. */
void call_args(struct connection *connection, const char *group, const char *method,
	       const struct arg *args, size_t count);
#define call_method(_connection, _group, _method) call_args(_connection, _group, _method, NULL, 0)
#define call_with(_connection, _group, _method, ...)                                               \
	call_args(_connection, _group, _method, (const struct arg[]){__VA_ARGS__},                 \
		  ARRAY_SIZE(((const struct arg[]){__VA_ARGS__})))

/* Compare the last answer. The name of the parameter can be NULL. */
void expect_result(void);
void expect_error(enum rpc_error code, const char *wrong);
/* An error that does not belong to a call */
void expect_general_error(enum rpc_error code);

/* Get a field of the last result. */
const struct field_value_r *get_field(const char *name);

/* Compare a string of the decoder. */
bool same(const struct zcbor_string *string, const char *text);

/* The connection breaks. The device gets no goodbye. */
void break_connection(struct connection *connection);

/* ---- The examples in messages.txt ---- */

struct example {
	/* A part of the session with this firmware */
	bool dialog;
	bool to_device;
	char name[32];
	struct packet packet;
};

/* Get the next example. Start with *position = 0. Return false after the last one. */
bool next_example(size_t *position, struct example *example);
void find_example(const char *name, struct example *example);

#endif /* TESTS_SUBSYS_RPC_CLIENT_H_ */
