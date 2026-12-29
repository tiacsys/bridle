# SPDX-FileCopyrightText: 2021-2026 TiaC Systems
# SPDX-FileCopyrightText: 2019-2021 Li-Pro.Net
# SPDX-License-Identifier: Apache-2.0

# zephyr-keep-sorted-start
add_subdirectory_ifdef(CONFIG_REINS reins)
add_subdirectory_ifdef(CONFIG_SHELL shell)
# zephyr-keep-sorted-stop
