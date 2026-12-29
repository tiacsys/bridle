# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# The launcher is an app like any other: it only uses the public API.
zephyr_library_named(reins_app_launcher)
zephyr_library_sources(launcher.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LANGUAGE_DE launcher_de.c)
