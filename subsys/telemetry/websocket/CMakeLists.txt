# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(websocket.c)
zephyr_linker_sources(SECTIONS websocket.ld)
zephyr_iterable_section(
  NAME http_resource_desc_telemetry_service
  KVMA RAM_REGION GROUP RODATA_REGION
)
