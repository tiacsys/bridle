# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# Uses up the memory of LVGL, to see what happens without it.
target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/widget_memory.c)
target_include_directories(app PRIVATE ${CMAKE_CURRENT_LIST_DIR})
