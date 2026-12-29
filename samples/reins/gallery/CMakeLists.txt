# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(reins_gallery VERSION 0.1)

# There is no code: the gallery is an app of Reins, and prj.conf enables it. But CMake
# needs at least one file.
target_sources(app PRIVATE ${ZEPHYR_BASE}/misc/empty_file.c)
