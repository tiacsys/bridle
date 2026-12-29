/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/*
 * The header of a compiled script. The compiler for the PC and the engine use
 * this file. Include <lua.h> first.
 *
 * Lua does not check bytecode, and damaged bytecode can stop the firmware. So
 * the engine gives Lua only a file with a header that fits:
 *
 *   0  4  magic: ESC "BRL"
 *   4  1  version of this header
 *   5  1  version of the bytecode format of Lua
 *   6  1  release of Lua
 *   7  1  size of the numbers of Lua
 *   8  1  CONFIG_LUA_SHORT_STRING_LENGTH
 *   9  1  flags: 1 if the names and line numbers are removed
 *  10  2  zero
 *  12  4  length of the bytecode, least significant byte first
 *  16  4  CRC-32 of the bytes 0 to 15 and of the bytecode
 *  20     bytecode of lua_dump()
 *
 * The settings of Lua that change what bytecode means, or how Lua loads it:
 *
 * - The sizes of the numbers (CONFIG_LUA_INTEGER_64BIT and
 *   CONFIG_LUA_FLOAT_64BIT): byte 7. Lua also checks them.
 * - CONFIG_LUA_SHORT_STRING_LENGTH: byte 8. The compiler uses an instruction
 *   for short strings only for names up to this length. With a shorter limit,
 *   the firmware reads nil from such a field, without an error.
 * - The byte order and the sizes of int and of an instruction: Lua checks them.
 *
 * The other settings change only the compiler (CONFIG_LUA_MAX_C_CALLS,
 * CONFIG_LUA_COMPAT) or only the run (the libraries, the conversions between
 * numbers and strings, sizes of buffers and caches, and checks).
 *
 * The checksum finds damage. It does not protect against somebody who makes a
 * file on purpose.
 */

#ifndef BRIDLE_SUBSYS_SCRIPT_BACKENDS_LUA_SCRIPT_BYTECODE_H_
#define BRIDLE_SUBSYS_SCRIPT_BACKENDS_LUA_SCRIPT_BYTECODE_H_

#define SCRIPT_BYTECODE_MAGIC_SIZE  4
#define SCRIPT_BYTECODE_VERSION     1
#define SCRIPT_BYTECODE_STRING      8
#define SCRIPT_BYTECODE_FLAGS       9
#define SCRIPT_BYTECODE_LENGTH      12
#define SCRIPT_BYTECODE_CHECKSUM    16
#define SCRIPT_BYTECODE_HEADER_SIZE 20

/* The flag for a script without names and line numbers */
#define SCRIPT_BYTECODE_STRIPPED 0x01

#define SCRIPT_BYTECODE_NUMBERS                                                                    \
	((sizeof(lua_Integer) == 8 ? 1 : 0) | (sizeof(lua_Number) == 8 ? 2 : 0))

/* The first bytes of each header that fits to this build */
#define SCRIPT_BYTECODE_START                                                                      \
	{0x1b,                                                                                     \
	 'B',                                                                                      \
	 'R',                                                                                      \
	 'L',                                                                                      \
	 SCRIPT_BYTECODE_VERSION,                                                                  \
	 (LUA_VERSION_MAJOR_N * 16 + LUA_VERSION_MINOR_N),                                         \
	 LUA_VERSION_RELEASE_N,                                                                    \
	 SCRIPT_BYTECODE_NUMBERS,                                                                  \
	 CONFIG_LUA_SHORT_STRING_LENGTH}

#endif /* BRIDLE_SUBSYS_SCRIPT_BACKENDS_LUA_SCRIPT_BYTECODE_H_ */
