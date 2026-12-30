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
zephyr_library_sources_ifdef(CONFIG_REINS_LANGUAGE_PSEUDO languages/pseudo.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LANGUAGE_SWITCHABLE reins_settings.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LAYOUTS reins_layout.c)
zephyr_library_sources_ifdef(CONFIG_REINS_SHELL reins_shell.c)
zephyr_library_sources_ifdef(CONFIG_REINS_SHELL_CAPTURE reins_capture.c)
zephyr_library_sources_ifdef(CONFIG_REINS_SHELL_TIME reins_shell_time.c)
zephyr_library_sources_ifdef(CONFIG_REINS_STATUS_BAR system_ui/reins_status_bar.c)
zephyr_library_sources_ifdef(CONFIG_REINS_STATUS_CLOCK system_ui/reins_status_clock.c)
zephyr_library_sources_ifdef(CONFIG_REINS_WATCH reins_watch.c)
zephyr_library_sources_ifdef(CONFIG_REINS_BACKEND_DUMMY backends/dummy/reins_dummy.c)

# The preprocessor cannot compare the string from Kconfig, so the macros of language.h look for
# this name to drop all other languages.
if(NOT CONFIG_REINS_LANGUAGE_DEFAULT MATCHES "^[A-Za-z0-9_]+$")
  message(FATAL_ERROR "CONFIG_REINS_LANGUAGE_DEFAULT is \"${CONFIG_REINS_LANGUAGE_DEFAULT}\", but "
    "the code of a language only has letters, digits and \"_\", such as \"pt_BR\"")
endif()
if(CONFIG_REINS_LANGUAGE_FIXED AND CONFIG_REINS_TRANSLATIONS)
  zephyr_compile_definitions(REINS_LANGUAGE_FIXED_${CONFIG_REINS_LANGUAGE_DEFAULT}=1)
endif()

if(CONFIG_REINS_SHELL_CAPTURE)
  target_sources(native_simulator INTERFACE reins_capture_bottom.c)
endif()
if(CONFIG_REINS_SHELL_TIME)
  target_sources(native_simulator INTERFACE reins_shell_time_bottom.c)
endif()

# In a function, because the file ends with return().
function(reins_check_way_home)
  include(system_ui/check_way_home.cmake)
endfunction()
reins_check_way_home()

# Kconfig.template.page defines the name of each page that has several versions.
function(reins_generate_page_names)
  get_cmake_property(variables VARIABLES)
  list(FILTER variables INCLUDE REGEX "^CONFIG_REINS_PAGE_NAME_.+$")
  list(SORT variables)
  set(names)
  foreach(variable ${variables})
    set(name "\"${${variable}}\"")
    if(NOT name MATCHES "^\"[^/]+/[^/]+\"$")
      message(FATAL_ERROR "${variable} is ${name}, but has to be \"<app>/<page>\"")
    elseif(name IN_LIST names)
      message(FATAL_ERROR "${variable}: another page is also called ${name}")
    endif()
    list(APPEND names "${name}")
  endforeach()
  list(JOIN names ", " names)
  set(content "/* Generated from Kconfig, do not edit */\n")
  if(names)
    string(APPEND content "#define REINS_PAGE_NAMES ${names}\n")
  endif()
  file(CONFIGURE OUTPUT ${CMAKE_CURRENT_BINARY_DIR}/reins_page_names.h CONTENT "${content}" @ONLY)
endfunction()
reins_generate_page_names()
zephyr_library_include_directories(${CMAKE_CURRENT_BINARY_DIR})

# Robot stories find the simulator and the keywords through this file.
if(CONFIG_REINS_SHELL AND CONFIG_NATIVE_LIBRARY)
  set(BRIDLE_ROBOT_DIR ${ZEPHYR_BRIDLE_MODULE_DIR}/scripts/robot)
  # Relative, so that the build folder can move
  file(RELATIVE_PATH BRIDLE_ROBOT_BINARY ${CMAKE_BINARY_DIR} ${PROJECT_BINARY_DIR}/${KERNEL_EXE_NAME})
  configure_file(${BRIDLE_ROBOT_DIR}/reins.resource.in ${CMAKE_BINARY_DIR}/reins.resource @ONLY)
endif()

# The others use reins_icons(), which this defines.
add_subdirectory(assets)
add_subdirectory(icons)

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
zephyr_iterable_section(NAME reins_text_plural KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_translation KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_translation_plural KVMA RAM_REGION GROUP RODATA_REGION)
# zephyr-keep-sorted-stop
