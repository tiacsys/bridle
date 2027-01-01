# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(reins_oven VERSION 0.1)

target_sources(app PRIVATE src/baking.c src/heater.c)
target_sources_ifdef(CONFIG_HEATER_PROGRAM app PRIVATE src/heater_program.c)
target_sources_ifdef(CONFIG_MONITOR_ONE_FILE app PRIVATE src/monitor_app.c)
target_sources_ifdef(CONFIG_MONITOR_MVP app PRIVATE
  src/monitor_mvp/monitor_presenter.c
  src/monitor_mvp/monitor_view.c
  )
target_sources_ifdef(CONFIG_MONITOR_MVVM app PRIVATE
  src/monitor_mvvm/monitor_view.c
  src/monitor_mvvm/monitor_view_model.c
  )
target_sources_ifdef(CONFIG_OVEN app PRIVATE src/alarm.c src/oven_app.c)
target_sources_ifdef(CONFIG_REINS_LANGUAGE_DE app PRIVATE src/oven_de.c)
target_include_directories(app PRIVATE src)
