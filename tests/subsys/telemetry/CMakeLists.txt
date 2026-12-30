# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(telemetry)

target_sources(app PRIVATE
  src/blocks.c
  src/decoder/telemetry_decode.c
  src/events.c
  src/hello.c
  src/main.c
  src/polled.c
  src/reader.c
  src/signals.c
  src/stress.c
)
target_include_directories(app PRIVATE src/decoder)
