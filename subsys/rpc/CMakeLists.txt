# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

zephyr_library()
zephyr_library_sources(
  rpc.c
  rpc_cbor.c
  rpc_message.c
)

zephyr_linker_sources(SECTIONS rpc.ld)
zephyr_iterable_section(NAME rpc_group KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME rpc_method KVMA RAM_REGION GROUP RODATA_REGION)
zephyr_iterable_section(NAME rpc_listener KVMA RAM_REGION GROUP RODATA_REGION)

# The version in the first message, see CONFIG_RPC_APP_VERSION
zephyr_get(APP_BUILD_VERSION SYSBUILD LOCAL)
if(EXISTS ${APPLICATION_SOURCE_DIR}/VERSION)
  zephyr_library_compile_definitions(RPC_VERSION_FILE)
elseif(DEFINED APP_BUILD_VERSION)
  zephyr_library_compile_definitions(RPC_BUILD_VERSION="${APP_BUILD_VERSION}")
endif()

add_subdirectory_ifdef(CONFIG_RPC_TCP tcp)
