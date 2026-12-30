# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_lvgl)

target_sources(app PRIVATE
  src/main.c
  )
# For the question of the fit check whether a text rolls
target_include_directories(app PRIVATE
  ${ZEPHYR_BRIDLE_MODULE_DIR}/subsys/reins/backends/lvgl
  )
reins_icons(SYMBOLS icons/red.svg COLOR icons/red.svg SIZES SMALL LARGE)
include(../widget_memory/widget_memory.cmake)
