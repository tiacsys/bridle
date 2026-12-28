# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_status_bar)

if(NOT CONFIG_REINS_BACKEND_LVGL)
  target_sources(app PRIVATE src/no_display.c)
elseif(CONFIG_REINS_STATUS_BAR_PRODUCT)
  target_sources(app PRIVATE src/product.c)
else()
  target_sources(app PRIVATE src/display.c)
  include(../widget_memory/widget_memory.cmake)
endif()
