# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(telemetry_sample)

target_sources(app PRIVATE src/signals.c)
if(NOT CONFIG_TELEMETRY_WEBSOCKET)
  # There is one reader: the browser or the console.
  target_sources(app PRIVATE src/console.c)
endif()

if(CONFIG_SCRIPT)
  target_sources(app PRIVATE src/script.c)
  bridle_script(steps.lua)
endif()
