# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# Wraps the dummy backend, to record what Reins does and to simulate errors.
target_sources(app PRIVATE ${CMAKE_CURRENT_LIST_DIR}/test_backend.c)
target_include_directories(app PRIVATE ${CMAKE_CURRENT_LIST_DIR})
