# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# The gallery is an app like any other: it only uses the public API.
zephyr_library_named(reins_app_gallery)
zephyr_library_sources(
  gallery.c
  gallery_dialogs.c
  gallery_effects.c
  gallery_layouts.c
  gallery_states.c
  gallery_theme.c
  )
zephyr_library_sources_ifdef(CONFIG_REINS_ASSETS gallery_picture.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LANGUAGE_DE gallery_de.c)
reins_icons(SYMBOLS notifications COLOR lightbulb)
reins_icons(COLOR design_ideas LAUNCHER)
if(CONFIG_REINS_ASSETS)
  reins_assets(assets/evening.svg assets/morning.svg)
endif()
