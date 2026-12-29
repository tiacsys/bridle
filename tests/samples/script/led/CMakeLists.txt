# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)

find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(sample_script_led)

# The sources of the sample, unchanged
set(sample ${BRIDLE_BASE}/samples/script/led)
target_include_directories(app PRIVATE ${sample}/src)
target_sources(app PRIVATE src/main.c ${sample}/src/led.c)
target_sources_ifdef(CONFIG_APP_LED_SHELL app PRIVATE ${sample}/src/led_shell.c)
target_sources_ifdef(CONFIG_APP_LED_LUA app PRIVATE ${sample}/src/led_lua.c)

set_source_files_properties(${sample}/src/led.c PROPERTIES
  COMPILE_OPTIONS "-include;${CMAKE_CURRENT_SOURCE_DIR}/src/fault.h"
)

bridle_script(${sample}/scripts/blink.lua)
