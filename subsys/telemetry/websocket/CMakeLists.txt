# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(websocket.c)
zephyr_linker_sources(SECTIONS websocket.ld)
zephyr_iterable_section(
  NAME http_resource_desc_telemetry_service
  KVMA RAM_REGION GROUP RODATA_REGION
)

if(CONFIG_TELEMETRY_WEBSOCKET_PAGE)
  # Also useful without the device: open this file in a browser.
  set(page ${ZEPHYR_BINARY_DIR}/telemetry.html)
  set(web ${CMAKE_CURRENT_LIST_DIR}/../web)
  set(bundle ${BRIDLE_BASE}/scripts/telemetry/bundle_page.py)
  file(GLOB_RECURSE web_files CONFIGURE_DEPENDS ${web}/*)

  add_custom_command(
    OUTPUT ${page}
    COMMAND ${PYTHON_EXECUTABLE} ${bundle} ${page}
    DEPENDS ${bundle} ${web_files}
    COMMENT "Generating the page of the telemetry"
  )
  generate_inc_file_for_target(
    ${ZEPHYR_CURRENT_LIBRARY}
    ${page}
    ${ZEPHYR_BINARY_DIR}/include/generated/telemetry_page.inc
    --gzip
  )
endif()
