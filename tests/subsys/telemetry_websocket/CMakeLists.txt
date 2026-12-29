# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(telemetry_websocket)

if(CONFIG_TELEMETRY_WEBSOCKET_HOST STREQUAL "localhost")
  target_sources(app PRIVATE src/host.c)
else()
  target_sources(app PRIVATE src/main.c)
endif()
