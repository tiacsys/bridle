# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)

find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project("Script LED" VERSION 0.1)

# The service and its two bindings, each binding in one file
target_sources(app PRIVATE src/led.c)
target_sources_ifdef(CONFIG_APP_LED_SHELL app PRIVATE src/led_shell.c)
target_sources_ifdef(CONFIG_APP_LED_LUA app PRIVATE src/led_lua.c)

# Put the scripts into the firmware.
if(CONFIG_APP_LED_LUA)
  bridle_script(scripts/blink.lua)
endif()
