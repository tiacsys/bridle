# SPDX-FileCopyrightText: 2021-2026 TiaC Systems
# SPDX-FileCopyrightText: 2019-2021 Li-Pro.Net
# SPDX-License-Identifier: Apache-2.0

# zephyr-keep-sorted-start
add_subdirectory_ifdef(CONFIG_RPC rpc)
add_subdirectory_ifdef(CONFIG_SCRIPT script)
add_subdirectory_ifdef(CONFIG_SHELL shell)
add_subdirectory_ifdef(CONFIG_TELEMETRY telemetry)
# zephyr-keep-sorted-stop

# Applications can call bridle_script() without the script engine too.
include(script/bridle_script.cmake)
