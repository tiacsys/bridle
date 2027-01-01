# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_way_back)

target_sources(app PRIVATE
  src/main.c
  )
target_include_directories(app PRIVATE
  ${ZEPHYR_BRIDLE_MODULE_DIR}/subsys/reins
  )

# Tell the test whether the build has shown the warning.
get_property(warned GLOBAL PROPERTY REINS_WARNED_NO_WAY_HOME)
target_compile_definitions(app PRIVATE WARNED_NO_WAY_HOME=$<BOOL:${warned}>)
