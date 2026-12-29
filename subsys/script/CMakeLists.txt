# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(script.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_PRINTK script_printk.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_REPL script_repl.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_SHELL script_shell.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_STATUS script_status.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_FS script_fs.c)

zephyr_linker_sources(SECTIONS script.ld)
zephyr_iterable_section(NAME script KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME script_listener KVMA RAM_REGION GROUP RODATA_REGION)

add_subdirectory_ifdef(CONFIG_SCRIPT_BACKEND_LUA backends/lua)
