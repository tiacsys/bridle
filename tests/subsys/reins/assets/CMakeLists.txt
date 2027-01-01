# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_assets)

target_sources(app PRIVATE
  src/main.c
  )
reins_assets(assets/bright.svg)
reins_assets(assets/hole.svg SIZE 40x20)

if(CONFIG_REINS_ASSETS_FILES)
  target_sources(app PRIVATE src/files.c)
  # For what the loader is doing, and to write damaged files
  target_include_directories(app PRIVATE
    ${ZEPHYR_BRIDLE_MODULE_DIR}/subsys/reins/assets
    ${ZEPHYR_BRIDLE_MODULE_DIR}/subsys/reins/backends/lvgl
    )
  reins_assets(assets/dark.svg)
  reins_assets(assets/huge.svg SIZE 400x240)
  reins_assets(assets/small.svg SIZE 100x100)
endif()
