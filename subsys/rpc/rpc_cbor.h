/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * Read and write CBOR for the RPC service. The messages come from outside, thus:
 * - The reader has a limit for lists in lists, and it needs no recursion.
 * - All lengths are definite. The option ZCBOR_CANONICAL is not necessary for this. It would change
 *   the messages of other services too.
 * - A text gets its zero at the end inside of the message, without a copy.
 */

#ifndef SUBSYS_RPC_RPC_CBOR_H_
#define SUBSYS_RPC_RPC_CBOR_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A call needs 3 levels. More are only possible in keys of open that the device does not know. */
#define RPC_CBOR_DEPTH 8

enum rpc_cbor_type {
	/* An integer from INT64_MIN to INT64_MAX */
	RPC_CBOR_INTEGER,
	/* An integer outside of this range. The member integer has only the sign: 0 or -1. */
	RPC_CBOR_HUGE,
	RPC_CBOR_REAL,
	RPC_CBOR_BOOL,
	RPC_CBOR_NULL,
	RPC_CBOR_TEXT,
	RPC_CBOR_BYTES,
	RPC_CBOR_LIST,
	RPC_CBOR_MAP,
	RPC_CBOR_TAG,
	/* Other simple values */
	RPC_CBOR_OTHER,
};

struct rpc_cbor_item {
	enum rpc_cbor_type type;
	/* TEXT and BYTES: the content */
	uint8_t *data;
	/* TEXT and BYTES: number of bytes. LIST: number of items. MAP: number of pairs */
	size_t size;
	union {
		int64_t integer;
		double real;
		bool boolean;
	};
};

struct rpc_cbor_reader {
	uint8_t *at;
	uint8_t *end;
};

/* Read one item. After a list or a map, its content follows. */
bool rpc_cbor_read(struct rpc_cbor_reader *reader, struct rpc_cbor_item *item);

/* Step over an item and its content. If this works, rpc_cbor_read() works for all of it too. */
bool rpc_cbor_skip(struct rpc_cbor_reader *reader);

/* True if the text of the item is in UTF-8 and has no zero inside */
bool rpc_cbor_is_text(const struct rpc_cbor_item *item);

/* Add a zero to the text. The head of the item in the message is not valid after this. */
char *rpc_cbor_terminate(struct rpc_cbor_item *item);

struct rpc_cbor_writer {
	uint8_t *at;
	uint8_t *end;
	/* The buffer was too small. */
	bool full;
};

void rpc_cbor_put_integer(struct rpc_cbor_writer *writer, int64_t value);
void rpc_cbor_put_unsigned(struct rpc_cbor_writer *writer, uint64_t value);
void rpc_cbor_put_float(struct rpc_cbor_writer *writer, float value);
void rpc_cbor_put_bool(struct rpc_cbor_writer *writer, bool value);
void rpc_cbor_put_null(struct rpc_cbor_writer *writer);
void rpc_cbor_put_bytes(struct rpc_cbor_writer *writer, const uint8_t *data, size_t size);
/* Only the head of a byte string */
void rpc_cbor_put_bytes_head(struct rpc_cbor_writer *writer, size_t size);
void rpc_cbor_put_list(struct rpc_cbor_writer *writer, size_t count);
void rpc_cbor_put_map(struct rpc_cbor_writer *writer, size_t count);
/*
 * The message always gets valid UTF-8: a wrong byte becomes a question mark, and a character that
 * is cut off at the end is dropped.
 */
void rpc_cbor_put_text(struct rpc_cbor_writer *writer, const char *text, size_t size);
void rpc_cbor_put_string(struct rpc_cbor_writer *writer, const char *text);

#endif /* SUBSYS_RPC_RPC_CBOR_H_ */
