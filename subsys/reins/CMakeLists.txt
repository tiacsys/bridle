# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(
  reins_back_stack.c
  reins_core.c
  reins_page_pool.c
  reins_registry.c
  )
zephyr_library_sources_ifdef(CONFIG_REINS_INPUT reins_input.c)
zephyr_library_sources_ifdef(CONFIG_REINS_SHELL reins_shell.c)
zephyr_library_sources_ifdef(CONFIG_REINS_SHELL_CAPTURE reins_capture.c)
zephyr_library_sources_ifdef(CONFIG_REINS_BACKEND_DUMMY backends/dummy/reins_dummy.c)

if(CONFIG_REINS_SHELL_CAPTURE)
  target_sources(native_simulator INTERFACE reins_capture_bottom.c)
endif()

add_subdirectory_ifdef(CONFIG_REINS_BACKEND_LVGL backends/lvgl)

zephyr_linker_sources(SECTIONS sections-rom.ld)

# zephyr-keep-sorted-start
zephyr_iterable_section(NAME reins_action KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_app KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_page KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_startup KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_text KVMA RAM_REGION GROUP RODATA_REGION)
# zephyr-keep-sorted-stop
