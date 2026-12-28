# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)

find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project("Hello Lua" VERSION 0.1)

target_sources(app PRIVATE src/main.c)

# Put the script into the firmware.
generate_inc_file_for_target(app
  src/hello.lua
  ${ZEPHYR_BINARY_DIR}/include/generated/hello.lua.inc
)
