# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(lua_library)

target_sources(app PRIVATE src/main.c)
target_sources_ifdef(CONFIG_LUA_PARSER app PRIVATE src/text.c)
target_sources_ifndef(CONFIG_LUA_PARSER app PRIVATE src/noparser.c)
target_sources_ifdef(CONFIG_LUA_INTERRUPT app PRIVATE src/interrupt.c)
target_sources_ifdef(CONFIG_LUA_STACK_CHECK app PRIVATE src/stack.c)
