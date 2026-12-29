# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project("Script Upload" VERSION 0.1)

target_sources(app PRIVATE src/main.c)

# A script of the firmware with the same name as scripts/blink.lua
bridle_script(scripts/firmware/blink.lua)
