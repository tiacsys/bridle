# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)

find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(sample_script_tour)

# The services of the sample and their functions for scripts, unchanged
set(sample ${BRIDLE_BASE}/samples/script/tour)
target_include_directories(app PRIVATE ${sample}/src)
target_sources(app PRIVATE
  src/main.c
  ${sample}/src/heater.c
  ${sample}/src/heater_lua.c
  ${sample}/src/pump.c
  ${sample}/src/pump_lua.c
)
