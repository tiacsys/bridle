# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(script.c script_params.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_PRINTK script_printk.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_REPL script_repl.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_RPC script_rpc.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_SHELL script_shell.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_STATUS script_status.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_FS script_fs.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_LOG script_log.c)
if(CONFIG_SCRIPT_LOG AND CONFIG_SCRIPT_SHELL)
  zephyr_library_sources(script_log_shell.c)
endif()
zephyr_library_sources_ifdef(CONFIG_SCRIPT_MCUMGR script_mcumgr.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_TELEMETRY script_telemetry.c)
zephyr_library_sources_ifdef(CONFIG_SCRIPT_TELEMETRY_MEMORY script_telemetry_memory.c)

if(CONFIG_SCRIPT_MCUMGR AND CONFIG_MCUMGR_GRP_FS)
  # Both answer the same commands, and only one of them can protect the files.
  message(FATAL_ERROR "CONFIG_SCRIPT_MCUMGR and CONFIG_MCUMGR_GRP_FS do not go together. "
                      "Switch off one of them. The snippet script-mcumgr enables "
                      "CONFIG_SCRIPT_MCUMGR.")
endif()

if(CONFIG_SCRIPT_MCUMGR)
  # The same helpers as the command groups of Zephyr use
  zephyr_library_include_directories(${ZEPHYR_BASE}/subsys/mgmt/mcumgr/util/include)
endif()

zephyr_linker_sources(SECTIONS script.ld)
zephyr_iterable_section(NAME script KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME script_listener KVMA RAM_REGION GROUP RODATA_REGION)

add_subdirectory_ifdef(CONFIG_SCRIPT_BACKEND_LUA backends/lua)
