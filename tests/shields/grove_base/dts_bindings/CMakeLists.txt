# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)

# the rigs of this test
list(APPEND BOARD_ROOT ${CMAKE_CURRENT_LIST_DIR})

find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(grove_base_rig)

target_sources(app PRIVATE src/main.c)
