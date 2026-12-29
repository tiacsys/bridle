# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(
  script_lua.c
  script_lua_libs.c
  script_lua_strands.c
)
zephyr_library_include_directories(../..)

zephyr_linker_sources(SECTIONS script_lua.ld)
zephyr_iterable_section(NAME script_lua_lib KVMA RAM_REGION GROUP RODATA_REGION)
