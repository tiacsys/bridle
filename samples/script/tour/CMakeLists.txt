# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)

find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project("Script Tour" VERSION 0.1)

target_sources(app PRIVATE src/heater.c src/pump.c)
target_sources_ifdef(CONFIG_SCRIPT_BACKEND_LUA app PRIVATE
  src/heater_lua.c
  src/pump_lua.c
)

# Put the scripts into the firmware.
bridle_script(
  scripts/background.lua
  scripts/cycle.lua
  scripts/dose.lua
  scripts/error.lua
  scripts/hang.lua
  scripts/hello.lua
  scripts/parallel.lua
  scripts/teardown.lua
  scripts/timer.lua
  scripts/wait.lua
)
