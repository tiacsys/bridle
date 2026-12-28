# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)

find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project("Lua Tests" VERSION 0.1)

target_sources(app PRIVATE src/main.c src/run.c)

# The test files come from the Lua sources, see modules/lang/lua in Bridle.
if(NOT DEFINED LUA_DIR)
  set(LUA_DIR ${WEST_TOPDIR}/modules/lang/lua)
endif()

file(GLOB test_files CONFIGURE_DEPENDS ${LUA_DIR}/testes/*.lua)
if(NOT test_files)
  message(FATAL_ERROR "Found no tests in '${LUA_DIR}/testes'. Run 'west update lua'.")
endif()

# all.lua is the driver of the whole suite. The command "lua_test run all"
# does its work here.
list(FILTER test_files EXCLUDE REGEX "/all\\.lua$")
list(SORT test_files)

# Put the files into the firmware, without changes, and make a list of them.
set(gen_dir ${ZEPHYR_BINARY_DIR}/include/generated)
set(data "")
set(list "")

foreach(file ${test_files})
  get_filename_component(name ${file} NAME_WE)
  generate_inc_file_for_target(app ${file} ${gen_dir}/lua_tests/${name}.lua.inc)
  string(APPEND data
    "static const char ${name}_lua[] = {\n"
    "#include <lua_tests/${name}.lua.inc>\n"
    "};\n"
  )
  string(APPEND list "\t{\"${name}\", ${name}_lua, sizeof(${name}_lua)},\n")
endforeach()

file(CONFIGURE OUTPUT ${gen_dir}/lua_tests/files.inc CONTENT
  "${data}\nstatic const struct test_file test_files[] = {\n${list}};\n" @ONLY
)
