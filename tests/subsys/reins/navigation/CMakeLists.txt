# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_navigation)

target_sources(app PRIVATE
  src/dialogs.c
  src/main.c
  )
target_include_directories(app PRIVATE
  ${ZEPHYR_BRIDLE_MODULE_DIR}/subsys/reins
  )
include(../test_backend/test_backend.cmake)
