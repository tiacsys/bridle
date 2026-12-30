# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(boot_number)

target_sources(app PRIVATE src/main.c)
target_sources_ifdef(CONFIG_TEST_DRIVER_ERROR app PRIVATE src/driver_error.c)
