# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_oven_logic)

set(oven_dir ${ZEPHYR_BRIDLE_MODULE_DIR}/samples/reins/oven/src)

# The headers of LVGL are not in the include path, so a file that uses them does not compile.
target_sources(app PRIVATE
  src/monitor_presenter.c
  src/oven_app.c
  src/timer_presenter.c
  ${oven_dir}/oven_app.c
  ${oven_dir}/oven_de.c
  ${oven_dir}/pages/monitor_presenter.c
  ${oven_dir}/pages/timer_presenter.c
  )
target_sources_ifdef(CONFIG_OVEN_PAGE_TIMER_CUSTOM app PRIVATE src/custom_timer.c)
target_include_directories(app PRIVATE ${oven_dir})
reins_icons(COLOR data_trending food LAUNCHER)
