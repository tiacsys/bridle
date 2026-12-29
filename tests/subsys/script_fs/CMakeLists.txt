# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(script_files)

target_sources(app PRIVATE src/common.c src/files.c)
target_sources_ifdef(CONFIG_SHELL app PRIVATE src/shell.c)
target_sources_ifdef(CONFIG_SCRIPT_LOG app PRIVATE src/log.c)
# For the function that forgets what the record of runs has in RAM
target_include_directories(app PRIVATE ${BRIDLE_BASE}/subsys/script)
target_sources_ifdef(CONFIG_SCRIPT_MCUMGR app PRIVATE src/upload.c)
bridle_script(src/same_name.lua)

# The header of an SMP packet, for the test of the upload
target_include_directories(app PRIVATE ${ZEPHYR_BASE}/subsys/mgmt/mcumgr/transport/include)
