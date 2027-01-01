# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_oven)

set(oven_dir ${ZEPHYR_BRIDLE_MODULE_DIR}/samples/reins/oven/src)

target_sources(app PRIVATE
  src/main.c
  ${oven_dir}/alarm.c
  ${oven_dir}/oven_app.c
  ${oven_dir}/oven_de.c
  ${oven_dir}/oven_widgets.c
  ${oven_dir}/pages/main.c
  ${oven_dir}/pages/monitor.c
  ${oven_dir}/pages/monitor_presenter.c
  ${oven_dir}/pages/timer_presenter.c
  ${oven_dir}/service/baking.c
  ${oven_dir}/service/heater.c
  )
target_sources_ifdef(CONFIG_OVEN_PAGE_TIMER_BUTTONS app PRIVATE ${oven_dir}/pages/timer_buttons.c)
target_sources_ifdef(CONFIG_OVEN_PAGE_TIMER_SLIDER app PRIVATE ${oven_dir}/pages/timer_slider.c)
target_include_directories(app PRIVATE ${oven_dir})
include(../widget_memory/widget_memory.cmake)

if(CONFIG_ASAN)
  target_sources(native_simulator INTERFACE src/leaks_bottom.c)
endif()
reins_icons(COLOR data_trending food LAUNCHER)
