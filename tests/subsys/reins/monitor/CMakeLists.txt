# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_monitor)

set(oven_dir ${ZEPHYR_BRIDLE_MODULE_DIR}/samples/reins/oven/src)

target_include_directories(app PRIVATE ${oven_dir})

if(CONFIG_LVGL)
  target_sources(app PRIVATE ${oven_dir}/monitor_mvvm/monitor_view_model.c src/view_model.c)
  target_include_directories(app PRIVATE ${oven_dir}/monitor_mvvm)
else()
  target_sources(app PRIVATE ${oven_dir}/monitor_mvp/monitor_presenter.c src/presenter.c)
  target_include_directories(app PRIVATE ${oven_dir}/monitor_mvp)
endif()
