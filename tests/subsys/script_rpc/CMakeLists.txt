# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(script_rpc)

# The small client of the tests of the RPC service
set(RPC_TEST ${BRIDLE_BASE}/tests/subsys/rpc)

target_sources(app PRIVATE
  src/main.c
  ${RPC_TEST}/src/client.c
  ${RPC_TEST}/src/decoder/rpc_decode.c
)
target_sources_ifdef(CONFIG_SCRIPT_FS app PRIVATE src/files.c)
target_include_directories(app PRIVATE ${RPC_TEST}/src ${RPC_TEST}/src/decoder)

generate_inc_file_for_target(app
  ${RPC_TEST}/messages.txt
  ${ZEPHYR_BINARY_DIR}/include/generated/messages.txt.inc
)
