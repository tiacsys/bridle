# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(
  script_lua.c
  script_lua_libs.c
  script_lua_strands.c
)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_PARAMS script_lua_params.c)
zephyr_library_include_directories(../..)

if(NOT CONFIG_LUA_PARSER AND NOT CONFIG_SCRIPT_LUA_BYTECODE)
  message(FATAL_ERROR
    "This firmware could run no script: without CONFIG_LUA_PARSER, the engine "
    "needs CONFIG_SCRIPT_LUA_BYTECODE, which has no support for big endian yet."
  )
endif()

if(CONFIG_SCRIPT_LUA_BYTECODE)
  if(NOT DEFINED LUA_DIR)
    set(LUA_DIR ${WEST_TOPDIR}/modules/lang/lua)
  endif()

  zephyr_library_sources(script_lua_bytecode.c)

  # The compiler for scripts runs on the PC, so it needs a project of its own.
  # It needs no network and no other compiler than the one of the PC.
  include(ExternalProject)
  ExternalProject_Add(bridle_luac
    SOURCE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/compiler
    BINARY_DIR ${CMAKE_BINARY_DIR}/bridle-luac
    CMAKE_ARGS
      -DLUA_DIR=${LUA_DIR}
      -DBRIDLE_LUA_DIR=${CMAKE_CURRENT_SOURCE_DIR}/../../../../modules/lang/lua
      -DAUTOCONF_H=${AUTOCONF_H}
      -DCMAKE_INSTALL_PREFIX=${CMAKE_BINARY_DIR}/bridle-luac/install
    BUILD_ALWAYS ON
    BUILD_BYPRODUCTS ${CMAKE_BINARY_DIR}/bridle-luac/bridle-luac
    INSTALL_COMMAND ""
  )
endif()

zephyr_linker_sources(SECTIONS script_lua.ld)
zephyr_iterable_section(NAME script_lua_lib KVMA RAM_REGION GROUP RODATA_REGION)
