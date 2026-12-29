# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(reins_launcher VERSION 0.1)

target_sources_ifdef(CONFIG_ABOUT app PRIVATE src/about.c)
target_sources_ifdef(CONFIG_LAMP app PRIVATE src/lamp.c)
