# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
list(APPEND EXTRA_ZEPHYR_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/../external_theme)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_theme)

target_sources(app PRIVATE
  src/main.c
  )
target_sources_ifdef(CONFIG_TEST_THEME_INCOMPLETE app PRIVATE src/incomplete_theme.c)
