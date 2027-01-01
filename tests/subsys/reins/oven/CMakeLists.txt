# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_oven)

set(oven_dir ${ZEPHYR_BRIDLE_MODULE_DIR}/samples/reins/oven/src)

target_sources(app PRIVATE
  src/main.c
  ${oven_dir}/alarm.c
  ${oven_dir}/baking.c
  ${oven_dir}/heater.c
  ${oven_dir}/oven_app.c
  ${oven_dir}/oven_de.c
  )
target_sources_ifdef(CONFIG_MONITOR_ONE_FILE app PRIVATE ${oven_dir}/monitor_app.c)
target_sources_ifdef(CONFIG_MONITOR_MVP app PRIVATE
  ${oven_dir}/monitor_mvp/monitor_presenter.c
  ${oven_dir}/monitor_mvp/monitor_view.c
  )
target_sources_ifdef(CONFIG_MONITOR_MVVM app PRIVATE
  ${oven_dir}/monitor_mvvm/monitor_view.c
  ${oven_dir}/monitor_mvvm/monitor_view_model.c
  )
target_include_directories(app PRIVATE ${oven_dir})
include(../widget_memory/widget_memory.cmake)

if(CONFIG_ASAN)
  target_sources(native_simulator INTERFACE src/leaks_bottom.c)
endif()
