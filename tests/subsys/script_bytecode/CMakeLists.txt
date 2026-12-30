# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(script_bytecode)

target_sources(app PRIVATE src/main.c)

# Scripts without names and line numbers, also in a firmware with the parser
set(dir ${ZEPHYR_BINARY_DIR}/include/generated)
foreach(name fault params raise timer wait)
  set(stripped ${CMAKE_CURRENT_BINARY_DIR}/${name}_stripped.luac)
  add_custom_command(
    OUTPUT ${stripped}
    COMMAND ${CMAKE_BINARY_DIR}/bridle-luac/bridle-luac -s
            ${CMAKE_CURRENT_SOURCE_DIR}/src/${name}.lua ${stripped}
    DEPENDS src/${name}.lua bridle_luac ${CMAKE_BINARY_DIR}/bridle-luac/bridle-luac
  )
  generate_inc_file_for_target(app ${stripped} ${dir}/${name}_stripped.luac.inc)
endforeach()

# The same script with line numbers, for the status and the trace
bridle_script_compile(src/wait.lua ${CMAKE_CURRENT_BINARY_DIR}/wait.luac)
generate_inc_file_for_target(app ${CMAKE_CURRENT_BINARY_DIR}/wait.luac ${dir}/wait.luac.inc)
bridle_script_compile(src/params.lua ${CMAKE_CURRENT_BINARY_DIR}/params.luac)
generate_inc_file_for_target(app ${CMAKE_CURRENT_BINARY_DIR}/params.luac ${dir}/params.luac.inc)

# The scripts of the engine tests that try to run forever, and two more
file(GLOB endless ${CMAKE_CURRENT_SOURCE_DIR}/../script/src/endless/endless_*.lua)

if(CONFIG_LUA_PARSER)
  # With the parser, the build keeps the text. Compile one script for the test.
  bridle_script_compile(src/work.lua ${CMAKE_CURRENT_BINARY_DIR}/work.luac)
  generate_inc_file_for_target(app ${CMAKE_CURRENT_BINARY_DIR}/work.luac ${dir}/work.luac.inc)
else()
  target_sources(app PRIVATE src/compiled.c)
  bridle_script(src/work.lua src/fault.lua ${endless})
endif()
