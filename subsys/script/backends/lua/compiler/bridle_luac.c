/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The compiler for scripts. It runs on the PC, and the build of a firmware makes
 * it from the sources and with the settings of the Lua of this firmware.
 */

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <lua.h>
#include <lauxlib.h>

#include "script_bytecode.h"

struct buffer {
	uint8_t *data;
	size_t size;
};

static int append(struct buffer *buffer, const void *data, size_t size)
{
	uint8_t *larger = realloc(buffer->data, buffer->size + size + 1);

	if (larger == NULL) {
		return 1;
	}
	if (size > 0) {
		memcpy(&larger[buffer->size], data, size);
	}
	buffer->data = larger;
	buffer->size += size;

	return 0;
}

static int writer(lua_State *L, const void *data, size_t size, void *user_data)
{
	(void)L;

	return append(user_data, data, size);
}

/* CRC-32 of IEEE 802.3, as crc32_ieee_update() of Zephyr */
static uint32_t checksum(uint32_t crc, const uint8_t *data, size_t size)
{
	crc = ~crc;
	for (size_t i = 0; i < size; i++) {
		crc ^= data[i];
		for (int bit = 0; bit < 8; bit++) {
			crc = (crc >> 1) ^ (0xedb88320U & (0U - (crc & 1U)));
		}
	}

	return ~crc;
}

static void put_le32(uint8_t *data, uint32_t value)
{
	for (int i = 0; i < 4; i++) {
		data[i] = (uint8_t)(value >> (8 * i));
	}
}

static int read_file(const char *path, struct buffer *buffer)
{
	FILE *file = fopen(path, "rb");
	char part[4096];
	size_t count;
	int rc = 0;

	if (file == NULL) {
		return 1;
	}
	while (rc == 0 && (count = fread(part, 1, sizeof(part), file)) > 0) {
		rc = append(buffer, part, count);
	}
	rc |= ferror(file);
	fclose(file);

	return rc;
}

/* The name of the script is the name of the file without its extension. */
static void chunk_name(const char *path, char *name, size_t size)
{
	const char *file = strrchr(path, '/');
	const char *extension;

	file = (file == NULL) ? path : file + 1;
	extension = strrchr(file, '.');
	snprintf(name, size, "@%.*s",
		 (int)((extension == NULL || extension == file) ? strlen(file)
								: (size_t)(extension - file)),
		 file);
}

int main(int argc, char **argv)
{
	static const uint8_t start[] = SCRIPT_BYTECODE_START;
	uint8_t header[SCRIPT_BYTECODE_HEADER_SIZE] = {0};
	struct buffer text = {0};
	struct buffer code = {0};
	int strip = argc > 1 && strcmp(argv[1], "-s") == 0;
	const char *input;
	const char *output;
	const char *source;
	char name[256];
	lua_State *L;
	uint32_t crc;
	size_t size;
	FILE *file;

	if (argc != 3 + strip) {
		fprintf(stderr,
			"usage: %s [-s] <script.lua> <compiled script>\n"
			"  -s  remove the names and line numbers\n",
			argv[0]);
		return 2;
	}
	input = argv[1 + strip];
	output = argv[2 + strip];

	if (read_file(input, &text) != 0) {
		fprintf(stderr, "cannot read %s\n", input);
		return 1;
	}

	source = (text.data == NULL) ? "" : (const char *)text.data;
	size = text.size;
	/* The engine skips a byte order mark in text, so the compiler does it too. */
	if (size >= 3 && memcmp(source, "\xef\xbb\xbf", 3) == 0) {
		source += 3;
		size -= 3;
	}
	/* A first line with "#!" is for a PC. Its line end stays, for the line numbers. */
	if (size > 0 && source[0] == '#') {
		while (size > 0 && source[0] != '\n') {
			source++;
			size--;
		}
	}

	chunk_name(input, name, sizeof(name));
	L = luaL_newstate();
	if (L == NULL) {
		fprintf(stderr, "not enough memory\n");
		return 1;
	}
	if (luaL_loadbufferx(L, source, size, name, "t") != LUA_OK) {
		fprintf(stderr, "%s\n", lua_tostring(L, -1));
		return 1;
	}
	if (lua_dump(L, writer, &code, strip) != 0) {
		fprintf(stderr, "not enough memory\n");
		return 1;
	}
	lua_close(L);

	memcpy(header, start, sizeof(start));
	header[SCRIPT_BYTECODE_FLAGS] = strip ? SCRIPT_BYTECODE_STRIPPED : 0;
	put_le32(&header[SCRIPT_BYTECODE_LENGTH], (uint32_t)code.size);
	crc = checksum(0, header, SCRIPT_BYTECODE_CHECKSUM);
	put_le32(&header[SCRIPT_BYTECODE_CHECKSUM], checksum(crc, code.data, code.size));

	file = fopen(output, "wb");
	if (file == NULL || fwrite(header, 1, sizeof(header), file) != sizeof(header) ||
	    fwrite(code.data, 1, code.size, file) != code.size || fclose(file) != 0) {
		fprintf(stderr, "cannot write %s\n", output);
		remove(output);
		return 1;
	}

	free(text.data);
	free(code.data);

	return 0;
}
