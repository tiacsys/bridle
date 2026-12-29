# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_shell)

target_sources(app PRIVATE src/common.c)
if(CONFIG_REINS_BACKEND_LVGL)
  target_sources(app PRIVATE src/display.c)
elseif(CONFIG_REINS_HOME STREQUAL "nowhere")
  target_sources(app PRIVATE src/off.c)
else()
  target_sources(app PRIVATE src/no_display.c)
  include(../test_backend/test_backend.cmake)
endif()
