/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Check the header of a compiled script, before Lua sees the bytecode. */

#include <string.h>

#include <zephyr/sys/byteorder.h>
#include <zephyr/sys/crc.h>

#include <lua.h>

#include "script_backend.h"
#include "script_bytecode.h"
#include "script_lua.h"

static const char *check(const uint8_t *data, size_t size)
{
	static const uint8_t start[] = SCRIPT_BYTECODE_START;
	uint32_t crc;

	if (size < SCRIPT_BYTECODE_HEADER_SIZE ||
	    memcmp(data, start, SCRIPT_BYTECODE_MAGIC_SIZE) != 0) {
		return "not a compiled script for this engine";
	}
	if (memcmp(data, start, SCRIPT_BYTECODE_STRING - 1) != 0) {
		return "compiled for another version of Lua or of the engine";
	}
	if (data[SCRIPT_BYTECODE_STRING - 1] != start[SCRIPT_BYTECODE_STRING - 1]) {
		return "compiled with other settings for numbers";
	}
	if (data[SCRIPT_BYTECODE_STRING] != start[SCRIPT_BYTECODE_STRING]) {
		return "compiled with another CONFIG_LUA_SHORT_STRING_LENGTH";
	}
	if (sys_get_le32(&data[SCRIPT_BYTECODE_LENGTH]) != size - SCRIPT_BYTECODE_HEADER_SIZE) {
		return "the compiled script has a wrong length";
	}

	crc = crc32_ieee_update(0, data, SCRIPT_BYTECODE_CHECKSUM);
	crc = crc32_ieee_update(crc, &data[SCRIPT_BYTECODE_HEADER_SIZE],
				size - SCRIPT_BYTECODE_HEADER_SIZE);
	if (sys_get_le32(&data[SCRIPT_BYTECODE_CHECKSUM]) != crc) {
		return "the compiled script is damaged";
	}

	return NULL;
}

bool script_lua_bytecode(const struct script *script, const char **data, size_t *size,
			 bool *stripped)
{
	const char *error = check((const uint8_t *)*data, *size);

	if (error != NULL) {
		script_fail("%s: %s", script->name, error);
		return false;
	}
	*stripped = ((*data)[SCRIPT_BYTECODE_FLAGS] & SCRIPT_BYTECODE_STRIPPED) != 0;
	*data += SCRIPT_BYTECODE_HEADER_SIZE;
	*size -= SCRIPT_BYTECODE_HEADER_SIZE;

	return true;
}
