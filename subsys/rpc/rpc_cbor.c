/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <math.h>
#include <string.h>

#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/util.h>

#include "rpc_cbor.h"

enum {
	MAJOR_UNSIGNED,
	MAJOR_NEGATIVE,
	MAJOR_BYTES,
	MAJOR_TEXT,
	MAJOR_LIST,
	MAJOR_MAP,
	MAJOR_TAG,
	MAJOR_OTHER,
};

/* Values of the major type "other" */
#define INFO_FALSE 20
#define INFO_TRUE  21
#define INFO_NULL  22
#define INFO_1     24 /* 1 byte follows. The next ones: 2, 4 and 8 bytes */
#define INFO_HALF  25
#define INFO_FLOAT 26
#define INFO_LAST  27

/* ---- UTF-8 ---- */

/* The length of the character at the start, 0 if it is wrong, or -1 if it is only cut off */
static int character_length(const uint8_t *text, size_t left)
{
	uint8_t first = text[0];
	uint8_t low = 0x80;
	uint8_t high = 0xbf;
	int length;

	if (first < 0x80) {
		return 1;
	} else if (first >= 0xc2 && first <= 0xdf) {
		length = 2;
	} else if (first >= 0xe0 && first <= 0xef) {
		length = 3;
	} else if (first >= 0xf0 && first <= 0xf4) {
		length = 4;
	} else {
		return 0;
	}

	/* The second byte: no longer form than necessary, no surrogates, nothing after U+10FFFF */
	if (first == 0xe0) {
		low = 0xa0;
	} else if (first == 0xed) {
		high = 0x9f;
	} else if (first == 0xf0) {
		low = 0x90;
	} else if (first == 0xf4) {
		high = 0x8f;
	}

	for (int i = 1; i < length; i++) {
		if (i >= left) {
			return -1;
		}
		if (text[i] < low || text[i] > high) {
			return 0;
		}
		low = 0x80;
		high = 0xbf;
	}

	return length;
}

/* ---- Read ---- */

static double half_to_double(uint16_t half)
{
	int exponent = (half >> 10) & 0x1f;
	int fraction = half & 0x3ff;
	double value;

	if (exponent == 0x1f) {
		value = fraction == 0 ? (double)INFINITY : (double)NAN;
	} else if (exponent == 0) {
		value = fraction / 16777216.0; /* 2^24 */
	} else {
		value = (fraction + 1024) * (double)(1U << exponent) / 33554432.0; /* 2^25 */
	}

	return (half & 0x8000) != 0 ? -value : value;
}

static double bits_to_double(uint64_t bits, uint8_t info)
{
	uint32_t bits_of_float = (uint32_t)bits;
	double value;
	float small;

	if (info == INFO_HALF) {
		return half_to_double((uint16_t)bits);
	}
	if (info == INFO_FLOAT) {
		memcpy(&small, &bits_of_float, sizeof(small));
		return (double)small;
	}
	memcpy(&value, &bits, sizeof(value));

	return value;
}

static bool read_head(struct rpc_cbor_reader *reader, uint8_t *major, uint8_t *info,
		      uint64_t *number)
{
	size_t size;

	if (reader->at == reader->end) {
		return false;
	}
	*major = *reader->at >> 5;
	*info = *reader->at & 0x1f;
	reader->at++;
	if (*info < INFO_1) {
		*number = *info;
		return true;
	}
	if (*info > INFO_LAST) {
		return false;
	}

	size = (size_t)1 << (*info - INFO_1);
	if (size > (size_t)(reader->end - reader->at)) {
		return false;
	}
	*number = 0;
	for (size_t i = 0; i < size; i++) {
		*number = *number << 8 | *reader->at++;
	}

	return true;
}

static bool read_other(struct rpc_cbor_item *item, uint8_t info, uint64_t number)
{
	switch (info) {
	case INFO_FALSE:
	case INFO_TRUE:
		item->type = RPC_CBOR_BOOL;
		item->boolean = info == INFO_TRUE;
		return true;
	case INFO_NULL:
		item->type = RPC_CBOR_NULL;
		return true;
	case INFO_1:
		item->type = RPC_CBOR_OTHER;
		/* The smaller numbers have a shorter form. */
		return number >= 32;
	case INFO_HALF:
	case INFO_FLOAT:
	case INFO_LAST:
		item->type = RPC_CBOR_REAL;
		item->real = bits_to_double(number, info);
		return true;
	default:
		item->type = RPC_CBOR_OTHER;
		return true;
	}
}

bool rpc_cbor_read(struct rpc_cbor_reader *reader, struct rpc_cbor_item *item)
{
	uint64_t number;
	uint8_t major;
	uint8_t info;
	size_t left;

	if (!read_head(reader, &major, &info, &number)) {
		return false;
	}
	left = reader->end - reader->at;

	switch (major) {
	case MAJOR_UNSIGNED:
	case MAJOR_NEGATIVE:
		if (number > INT64_MAX) {
			item->type = RPC_CBOR_HUGE;
			item->integer = major == MAJOR_UNSIGNED ? 0 : -1;
			return true;
		}
		item->type = RPC_CBOR_INTEGER;
		item->integer = major == MAJOR_UNSIGNED ? (int64_t)number : -1 - (int64_t)number;
		return true;
	case MAJOR_BYTES:
	case MAJOR_TEXT:
		if (number > left) {
			return false;
		}
		item->type = major == MAJOR_TEXT ? RPC_CBOR_TEXT : RPC_CBOR_BYTES;
		item->data = reader->at;
		item->size = (size_t)number;
		reader->at += item->size;
		return true;
	case MAJOR_LIST:
	case MAJOR_MAP:
		/* Each item has at least 1 byte. */
		if (number > (major == MAJOR_MAP ? left / 2 : left)) {
			return false;
		}
		item->type = major == MAJOR_MAP ? RPC_CBOR_MAP : RPC_CBOR_LIST;
		item->size = (size_t)number;
		return true;
	case MAJOR_TAG:
		item->type = RPC_CBOR_TAG;
		return true;
	default:
		return read_other(item, info, number);
	}
}

bool rpc_cbor_skip(struct rpc_cbor_reader *reader)
{
	size_t left[RPC_CBOR_DEPTH + 1];
	struct rpc_cbor_item item;
	int depth = 0;
	size_t inside;

	left[0] = 1;
	while (true) {
		while (left[depth] == 0) {
			if (depth == 0) {
				return true;
			}
			depth--;
		}
		left[depth]--;

		if (!rpc_cbor_read(reader, &item)) {
			return false;
		}
		switch (item.type) {
		case RPC_CBOR_LIST:
			inside = item.size;
			break;
		case RPC_CBOR_MAP:
			inside = 2 * item.size;
			break;
		case RPC_CBOR_TAG:
			inside = 1;
			break;
		default:
			continue;
		}
		if (++depth > RPC_CBOR_DEPTH) {
			return false;
		}
		left[depth] = inside;
	}
}

bool rpc_cbor_is_text(const struct rpc_cbor_item *item)
{
	int length;

	for (size_t i = 0; i < item->size; i += length) {
		length = character_length(&item->data[i], item->size - i);
		if (length <= 0 || item->data[i] == '\0') {
			return false;
		}
	}

	return true;
}

char *rpc_cbor_terminate(struct rpc_cbor_item *item)
{
	/* The head has at least 1 byte, and it is not necessary any more. */
	item->data--;
	memmove(item->data, item->data + 1, item->size);
	item->data[item->size] = '\0';

	return (char *)item->data;
}

/* ---- Write ---- */

static void put_raw(struct rpc_cbor_writer *writer, const void *data, size_t size)
{
	if (writer->full || size > (size_t)(writer->end - writer->at)) {
		writer->full = true;
		return;
	}
	if (size > 0) {
		memcpy(writer->at, data, size);
		writer->at += size;
	}
}

static void put_head(struct rpc_cbor_writer *writer, uint8_t major, uint64_t number)
{
	uint8_t head[1 + sizeof(uint64_t)];
	int log;

	if (number < INFO_1) {
		head[0] = major << 5 | (uint8_t)number;
		put_raw(writer, head, 1);
		return;
	}

	log = number <= UINT8_MAX ? 0 : number <= UINT16_MAX ? 1 : number <= UINT32_MAX ? 2 : 3;
	head[0] = major << 5 | (INFO_1 + log);
	/* All 8 bytes in a buffer. Only the first ones are a part of the message. */
	sys_put_be64(number << (64 - (8 << log)), &head[1]);
	put_raw(writer, head, 1 + ((size_t)1 << log));
}

void rpc_cbor_put_integer(struct rpc_cbor_writer *writer, int64_t value)
{
	if (value >= 0) {
		put_head(writer, MAJOR_UNSIGNED, value);
	} else {
		put_head(writer, MAJOR_NEGATIVE, -1 - value);
	}
}

void rpc_cbor_put_unsigned(struct rpc_cbor_writer *writer, uint64_t value)
{
	put_head(writer, MAJOR_UNSIGNED, value);
}

void rpc_cbor_put_float(struct rpc_cbor_writer *writer, float value)
{
	uint8_t data[1 + sizeof(uint32_t)] = {MAJOR_OTHER << 5 | INFO_FLOAT};
	uint32_t bits;

	memcpy(&bits, &value, sizeof(bits));
	sys_put_be32(bits, &data[1]);
	put_raw(writer, data, sizeof(data));
}

void rpc_cbor_put_bool(struct rpc_cbor_writer *writer, bool value)
{
	put_head(writer, MAJOR_OTHER, value ? INFO_TRUE : INFO_FALSE);
}

void rpc_cbor_put_null(struct rpc_cbor_writer *writer)
{
	put_head(writer, MAJOR_OTHER, INFO_NULL);
}

void rpc_cbor_put_bytes_head(struct rpc_cbor_writer *writer, size_t size)
{
	put_head(writer, MAJOR_BYTES, size);
}

void rpc_cbor_put_bytes(struct rpc_cbor_writer *writer, const uint8_t *data, size_t size)
{
	put_head(writer, MAJOR_BYTES, size);
	put_raw(writer, data, size);
}

void rpc_cbor_put_list(struct rpc_cbor_writer *writer, size_t count)
{
	put_head(writer, MAJOR_LIST, count);
}

void rpc_cbor_put_map(struct rpc_cbor_writer *writer, size_t count)
{
	put_head(writer, MAJOR_MAP, count);
}

void rpc_cbor_put_text(struct rpc_cbor_writer *writer, const char *text, size_t size)
{
	const uint8_t *bytes = (const uint8_t *)text;
	uint8_t *start;
	int length;

	/* Drop a character that is cut off. Its first byte is one of the last 3. */
	for (size_t i = size - MIN(size, 3); i < size; i++) {
		if (character_length(&bytes[i], size - i) < 0) {
			size = i;
		}
	}

	put_head(writer, MAJOR_TEXT, size);
	start = writer->at;
	put_raw(writer, text, size);
	if (writer->full) {
		return;
	}
	for (size_t i = 0; i < size; i += length) {
		length = character_length(&start[i], size - i);
		if (length <= 0) {
			start[i] = '?';
			length = 1;
		}
	}
}

void rpc_cbor_put_string(struct rpc_cbor_writer *writer, const char *text)
{
	rpc_cbor_put_text(writer, text, strlen(text));
}
