# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(
  reins_core.c
  reins_registry.c
  )

zephyr_linker_sources(SECTIONS sections-rom.ld)

# zephyr-keep-sorted-start
zephyr_iterable_section(NAME reins_app KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_page KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_startup KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME reins_text KVMA RAM_REGION GROUP RODATA_REGION)
# zephyr-keep-sorted-stop
