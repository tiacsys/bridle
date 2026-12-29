# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_heater)

set(oven_dir ${ZEPHYR_BRIDLE_MODULE_DIR}/samples/reins/oven/src)

target_sources(app PRIVATE ${oven_dir}/service/heater.c)
target_include_directories(app PRIVATE ${oven_dir})

if(CONFIG_HEATER_PROGRAM)
  target_sources(app PRIVATE ${oven_dir}/service/heater_program.c src/program.c)
else()
  target_sources(app PRIVATE src/main.c)
endif()
