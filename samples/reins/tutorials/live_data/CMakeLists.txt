# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(reins_live_data VERSION 0.1)

target_sources(app PRIVATE
  src/bake_app.c
  src/pages/main.c
  src/pages/time.c
  src/service/heater.c
  )
target_include_directories(app PRIVATE src)
