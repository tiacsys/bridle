# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.28.0)
find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})
project(script_engine)

target_sources(app PRIVATE
  src/event_lua.c
  src/heater_lua.c
  src/lifecycle.c
  src/limits.c
  src/main.c
  src/result.c
  src/strands.c
  src/wait.c
)
target_sources_ifdef(CONFIG_SCRIPT_REPL app PRIVATE src/repl.c)
target_sources_ifdef(CONFIG_SCRIPT_STATUS app PRIVATE src/collect.c src/status.c)
target_sources_ifdef(CONFIG_SCRIPT_TRACE app PRIVATE src/trace.c)
target_sources_ifdef(CONFIG_SHELL app PRIVATE src/shell.c)

bridle_script(
  src/endless/endless_add.lua
  src/endless/endless_cancel.lua
  src/endless/endless_close.lua
  src/endless/endless_collect.lua
  src/endless/endless_compare.lua
  src/endless/endless_concat.lua
  src/endless/endless_condition.lua
  src/endless/endless_conditions.lua
  src/endless/endless_equal.lua
  src/endless/endless_find.lua
  src/endless/endless_find_text.lua
  src/endless/endless_fmod.lua
  src/endless/endless_for.lua
  src/endless/endless_format.lua
  src/endless/endless_gsub.lua
  src/endless/endless_handler.lua
  src/endless/endless_join.lua
  src/endless/endless_loop.lua
  src/endless/endless_max.lua
  src/endless/endless_memory.lua
  src/endless/endless_metamethod.lua
  src/endless/endless_move.lua
  src/endless/endless_nested.lua
  src/endless/endless_next.lua
  src/endless/endless_packsize.lua
  src/endless/endless_parallel.lua
  src/endless/endless_pattern.lua
  src/endless/endless_pcall.lua
  src/endless/endless_set.lua
  src/endless/endless_set_fail.lua
  src/endless/endless_sleep.lua
  src/endless/endless_sort.lua
  src/endless/endless_spawn.lua
  src/endless/endless_strand_close.lua
  src/endless/endless_strand_memory.lua
  src/endless/endless_tonumber.lua
  src/endless/endless_tostring.lua
  src/endless/endless_text.lua
  src/endless/endless_true.lua
  src/endless/endless_weak.lua
  src/endless/endless_xpcall.lua
  src/endless/endless_zeros.lua
  src/deep_gsub.lua
  src/deep_pcall.lua
  src/heat.lua
  src/same-name.lua
  src/same_name.lua
  src/waiting.lua
)

if(CONFIG_LUA_LIB_COROUTINE)
  bridle_script(
    src/endless/endless_co_close.lua
    src/endless/endless_co_self.lua
    src/endless/endless_co_strand.lua
    src/endless/endless_co_wrap.lua
    src/endless/endless_co_yield.lua
    src/endless/endless_dead.lua
    src/endless/endless_resume.lua
    src/endless/endless_wrap.lua
    src/endless/teardown_close.lua
    src/endless/teardown_resume.lua
    src/endless/teardown_self.lua
    src/endless/teardown_wrap.lua
  )
endif()

if(CONFIG_LUA_LIB_UTF8)
  bridle_script(src/endless/endless_utf8.lua)
endif()
