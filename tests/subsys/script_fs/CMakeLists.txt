# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(script_files)

target_sources(app PRIVATE src/common.c src/files.c)
target_sources_ifdef(CONFIG_SHELL app PRIVATE src/shell.c)
bridle_script(src/same_name.lua)
