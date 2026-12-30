# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(reins_launcher VERSION 0.1)

target_sources_ifdef(CONFIG_ABOUT app PRIVATE
  src/about/about_app.c
  src/about/pages/license.c
  src/about/pages/main.c
  )
target_sources_ifdef(CONFIG_LAMP app PRIVATE
  src/lamp/lamp_app.c
  src/lamp/pages/brightness.c
  src/lamp/pages/color.c
  src/lamp/pages/main.c
  )
if(CONFIG_LAMP)
  reins_icons(SYMBOLS power_settings_new visibility water_drop)
  reins_icons(COLOR lightbulb LAUNCHER)
endif()
if(CONFIG_ABOUT)
  reins_icons(COLOR question_circle LAUNCHER)
endif()
target_sources_ifdef(CONFIG_REINS_LANGUAGE_DE app PRIVATE src/launcher_de.c)
target_include_directories(app PRIVATE src)
