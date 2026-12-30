# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(telemetry.c telemetry_message.c)
zephyr_library_sources_ifdef(CONFIG_TELEMETRY_POLL telemetry_poll.c)
zephyr_library_sources_ifdef(CONFIG_TELEMETRY_KERNEL telemetry_kernel.c)

zephyr_linker_sources(SECTIONS telemetry.ld)
zephyr_iterable_section(NAME telemetry_group KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME telemetry_state KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME telemetry_poll KVMA RAM_REGION GROUP RODATA_REGION)

add_subdirectory_ifdef(CONFIG_TELEMETRY_WEBSOCKET websocket)
