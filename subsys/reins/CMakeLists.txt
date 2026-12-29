# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_include_directories(.)
zephyr_library_sources(
  reins_back_stack.c
  reins_core.c
  reins_page_pool.c
  reins_registry.c
  )
zephyr_library_sources_ifdef(CONFIG_REINS_DIALOG system_ui/reins_dialog.c)
zephyr_library_sources_ifdef(CONFIG_REINS_INPUT reins_input.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LANGUAGE_DE languages/de.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LANGUAGE_FIXED reins_language_fixed.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LANGUAGE_SWITCHABLE reins_settings.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LAYOUTS reins_layout.c)
zephyr_library_sources_ifdef(CONFIG_REINS_SHELL reins_shell.c)
zephyr_library_sources_ifdef(CONFIG_REINS_SHELL_CAPTURE reins_capture.c)
zephyr_library_sources_ifdef(CONFIG_REINS_STATUS_BAR system_ui/reins_status_bar.c)
zephyr_library_sources_ifdef(CONFIG_REINS_STATUS_CLOCK system_ui/reins_status_clock.c)
zephyr_library_sources_ifdef(CONFIG_REINS_WATCH reins_watch.c)
zephyr_library_sources_ifdef(CONFIG_REINS_BACKEND_DUMMY backends/dummy/reins_dummy.c)

if(CONFIG_REINS_SHELL_CAPTURE)
  target_sources(native_simulator INTERFACE reins_capture_bottom.c)
endif()

# In a function, because the file ends with return().
function(reins_check_way_home)
  include(system_ui/check_way_home.cmake)
endfunction()
reins_check_way_home()

# Robot stories find the simulator and the keywords through this file.
if(CONFIG_REINS_SHELL AND CONFIG_NATIVE_LIBRARY)
  set(BRIDLE_ROBOT_DIR ${ZEPHYR_BRIDLE_MODULE_DIR}/scripts/robot)
  # Relative, so that the build folder can move
  file(RELATIVE_PATH BRIDLE_ROBOT_BINARY ${CMAKE_BINARY_DIR} ${PROJECT_BINARY_DIR}/${KERNEL_EXE_NAME})
  configure_file(${BRIDLE_ROBOT_DIR}/reins.resource.in ${CMAKE_BINARY_DIR}/reins.resource @ONLY)
endif()

# zephyr-keep-sorted-start
add_subdirectory_ifdef(CONFIG_BUCKLES buckles)
add_subdirectory_ifdef(CONFIG_REINS_BACKEND_LVGL backends/lvgl)
# zephyr-keep-sorted-stop

zephyr_linker_sources(SECTIONS sections-rom.ld)

# Apps have libraries of their own, so they come last.
add_subdirectory_ifdef(CONFIG_REINS_APP_GALLERY apps/gallery)
add_subdirectory_ifdef(CONFIG_REINS_APP_LAUNCHER apps/launcher)

# zephyr-keep-sorted-start
zephyr_iterable_section(NAME reins_action KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_app KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_language KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_page KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_page_watch KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_startup KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_status_item KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_text KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_translation KVMA RAM_REGION GROUP RODATA_REGION)
# zephyr-keep-sorted-stop
