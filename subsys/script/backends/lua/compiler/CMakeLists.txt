# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# A program for the PC. The build of a firmware configures this directory with
# the compiler of the PC and gives these variables: LUA_DIR, BRIDLE_LUA_DIR,
# AUTOCONF_H.
cmake_minimum_required(VERSION 3.28.0)
project(bridle_luac C)

set(include_dir ${CMAKE_CURRENT_BINARY_DIR}/include)

foreach(header lua.h lauxlib.h lualib.h)
  configure_file(${LUA_DIR}/${header} ${include_dir}/${header} COPYONLY)
endforeach()
configure_file(${BRIDLE_LUA_DIR}/luaconf.h.in ${include_dir}/luaconf.h @ONLY)

# The settings of the firmware, without the parts that need Zephyr
file(WRITE ${include_dir}/host.h.new
  "#include \"${AUTOCONF_H}\"\n"
  "#undef CONFIG_PICOLIBC\n"
  "#undef CONFIG_LUA_STACK_CHECK\n"
)
file(COPY_FILE ${include_dir}/host.h.new ${include_dir}/host.h ONLY_IF_DIFFERENT)

set(sources
  lapi lauxlib lcode lctype ldebug ldo ldump lfunc lgc llex lmem lobject lopcodes
  lparser lstate lstring ltable ltm lundump lvm lzio
)
list(TRANSFORM sources PREPEND ${LUA_DIR}/)
list(TRANSFORM sources APPEND .c)

add_executable(bridle-luac bridle_luac.c ${sources})
target_include_directories(bridle-luac PRIVATE ${include_dir} ${LUA_DIR} ..)
target_compile_options(bridle-luac PRIVATE
  "SHELL:-include ${include_dir}/host.h"
  "SHELL:-include ${include_dir}/luaconf.h"
)
target_link_libraries(bridle-luac PRIVATE m)
