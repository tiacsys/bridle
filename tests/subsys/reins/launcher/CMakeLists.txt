# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
list(APPEND EXTRA_ZEPHYR_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/../external_app)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_launcher)

target_sources(app PRIVATE
  src/main.c
  )
# One app of the test has an icon, and the launcher shows the other one for the rest.
reins_icons(COLOR apps lightbulb LAUNCHER)
