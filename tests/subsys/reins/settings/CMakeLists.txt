# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(bridle_reins_settings)

target_sources(app PRIVATE src/main.c)
if(CONFIG_REINS_LANGUAGE_PSEUDO AND CONFIG_REINS_LANGUAGE_FIXED)
  target_sources(app PRIVATE src/fixed_artificial.c)
elseif(CONFIG_REINS_LANGUAGE_FIXED)
  target_sources(app PRIVATE src/fixed.c)
else()
  target_sources(app PRIVATE src/translations.c)
  target_sources_ifdef(CONFIG_SETTINGS_CUSTOM app PRIVATE src/storage.c src/saved.c)
  target_sources_ifndef(CONFIG_SETTINGS_CUSTOM app PRIVATE src/not_saved.c)
endif()
target_include_directories(app PRIVATE
  ${ZEPHYR_BRIDLE_MODULE_DIR}/subsys/reins
  )
include(../test_backend/test_backend.cmake)
