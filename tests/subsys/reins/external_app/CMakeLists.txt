# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

if(CONFIG_GARAGE)
  zephyr_include_directories(include)
  zephyr_library()
  zephyr_library_sources(garage.c)
  # With CONFIG_GARAGE_PAGE_LIGHT_CUSTOM, the product brings the page.
  zephyr_library_sources_ifdef(CONFIG_GARAGE_PAGE_LIGHT_DIMMER light_dimmer.c)
  zephyr_library_sources_ifdef(CONFIG_GARAGE_PAGE_LIGHT_SWITCH light_switch.c)
endif()
