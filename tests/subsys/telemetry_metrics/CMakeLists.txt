# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(telemetry_metrics)

# The decoder for the messages comes from the tests of the telemetry service.
set(decoder ${CMAKE_CURRENT_SOURCE_DIR}/../telemetry/src/decoder)

target_sources(app PRIVATE
  ${decoder}/telemetry_decode.c
  src/main.c
)
target_include_directories(app PRIVATE ${decoder})
