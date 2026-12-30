# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(reins_oven VERSION 0.1)

target_sources(app PRIVATE src/service/baking.c src/service/heater.c)
target_sources_ifdef(CONFIG_HEATER_PROGRAM app PRIVATE src/service/heater_program.c)
target_sources_ifdef(CONFIG_MONITOR app PRIVATE
  src/pages/monitor.c
  src/pages/monitor_presenter.c
  )
target_sources_ifdef(CONFIG_OVEN app PRIVATE
  src/alarm.c
  src/oven_app.c
  src/oven_widgets.c
  src/pages/main.c
  src/pages/timer_presenter.c
  )
# With CONFIG_OVEN_PAGE_TIMER_CUSTOM, the product brings the page.
target_sources_ifdef(CONFIG_OVEN_PAGE_TIMER_BUTTONS app PRIVATE src/pages/timer_buttons.c)
target_sources_ifdef(CONFIG_OVEN_PAGE_TIMER_SLIDER app PRIVATE src/pages/timer_slider.c)
target_sources_ifdef(CONFIG_REINS_LANGUAGE_DE app PRIVATE src/oven_de.c)
target_include_directories(app PRIVATE src)

# What the launcher shows
reins_icons(COLOR data_trending food LAUNCHER)
