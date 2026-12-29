# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

if(CONFIG_MEADOW_THEME)
  zephyr_library()
  zephyr_library_sources(meadow.c)
endif()
