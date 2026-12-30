# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(rpc)

target_sources(app PRIVATE
  src/attacks.c
  src/calls.c
  src/claims.c
  src/client.c
  src/decoder/rpc_decode.c
  src/description.c
  src/main.c
  src/messages.c
  src/services.c
  src/session.c
)
target_include_directories(app PRIVATE src/decoder)

# A test starts a claim just before the service locks its mutex.
zephyr_ld_options(-Wl,--wrap=z_impl_k_mutex_lock)

generate_inc_file_for_target(app
  messages.txt
  ${ZEPHYR_BINARY_DIR}/include/generated/messages.txt.inc
)
