# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

if(CONFIG_GARAGE)
  zephyr_include_directories(include)
  zephyr_library()
  zephyr_library_sources(garage.c)
endif()
