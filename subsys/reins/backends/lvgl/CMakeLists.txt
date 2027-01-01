# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# These files belong to the library of Reins.
zephyr_library_sources(
  reins_lvgl.c
  reins_lvgl_asset.c
  reins_lvgl_focus.c
  reins_lvgl_icon.c
  reins_lvgl_text.c
  reins_lvgl_theme.c
  )
zephyr_library_sources_ifdef(CONFIG_REINS_ASSETS_FILES reins_lvgl_asset_file.c)
zephyr_library_sources_ifdef(CONFIG_REINS_BACKEND_LVGL_MEMORY_CHECK reins_lvgl_memory.c)
zephyr_library_sources_ifdef(CONFIG_REINS_DIALOG reins_lvgl_dialog.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LVGL_BAR_GLIDE reins_lvgl_glide.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LVGL_CONTRAST reins_lvgl_contrast.c)
zephyr_library_sources_ifdef(CONFIG_REINS_SHELL reins_lvgl_describe.c reins_lvgl_fit.c)
zephyr_library_sources_ifdef(CONFIG_REINS_STATUS_BAR reins_lvgl_status_bar.c)
zephyr_library_sources_ifdef(CONFIG_REINS_STATUS_BAR_BRIDLE status_bars/bridle.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LVGL_TEXT_ROLL reins_lvgl_roll.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LVGL_THEME_CHESTNUT themes/chestnut.c)
zephyr_library_sources_ifdef(CONFIG_REINS_LVGL_FONT_MONTSERRAT_DE
  fonts/reins_lvgl_montserrat_14.c
  fonts/reins_lvgl_montserrat_18.c
  fonts/reins_lvgl_montserrat_28.c
  )
zephyr_library_sources_ifdef(CONFIG_REINS_TRANSITION_SLIDE reins_lvgl_transition.c)

if(CONFIG_REINS_STATUS_BAR_BRIDLE)
  reins_icons(SYMBOLS chevron_left home)
endif()
