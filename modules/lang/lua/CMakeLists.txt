# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# The Lua repository has no Zephyr module file. This directory builds it as a
# part of the Bridle module. Set LUA_DIR to use sources from another place.
if(NOT DEFINED LUA_DIR)
  set(LUA_DIR ${WEST_TOPDIR}/modules/lang/lua)
endif()

if(NOT EXISTS ${LUA_DIR}/lua.h)
  message(FATAL_ERROR
    "Found no Lua sources in '${LUA_DIR}'. Run 'west update lua', or set LUA_DIR."
  )
endif()

# The headers of Lua include "luaconf.h" from their own directory. Thus the
# public headers are copied next to the luaconf.h of Bridle. LUA_DIR is not in
# the include path, because its headers do not know the Kconfig options.
set(LUA_INCLUDE_DIR ${CMAKE_CURRENT_BINARY_DIR}/include)

foreach(header lua.h lauxlib.h lualib.h)
  configure_file(${LUA_DIR}/${header} ${LUA_INCLUDE_DIR}/${header} COPYONLY)
endforeach()
configure_file(luaconf.h.in ${LUA_INCLUDE_DIR}/luaconf.h @ONLY)

zephyr_include_directories(${LUA_INCLUDE_DIR} include)

zephyr_library_named(lua)

# The Lua sources find their own luaconf.h first. The include guard of Lua
# makes it empty after this one.
zephyr_library_compile_options(
  "SHELL:$<TARGET_PROPERTY:compiler,include_file> ${LUA_INCLUDE_DIR}/luaconf.h"
)
zephyr_library_include_directories(${LUA_DIR})

zephyr_library_sources(
  ${LUA_DIR}/lapi.c
  ${LUA_DIR}/lauxlib.c
  ${LUA_DIR}/lbaselib.c
  ${LUA_DIR}/lctype.c
  ${LUA_DIR}/ldebug.c
  ${LUA_DIR}/ldo.c
  ${LUA_DIR}/ldump.c
  ${LUA_DIR}/lfunc.c
  ${LUA_DIR}/lgc.c
  ${LUA_DIR}/lmem.c
  ${LUA_DIR}/lobject.c
  ${LUA_DIR}/lopcodes.c
  ${LUA_DIR}/lstate.c
  ${LUA_DIR}/lstring.c
  ${LUA_DIR}/ltable.c
  ${LUA_DIR}/ltm.c
  ${LUA_DIR}/lundump.c
  ${LUA_DIR}/lvm.c
  ${LUA_DIR}/lzio.c
  src/collect.c
  src/constants.c
  src/error.c
  src/files.c
  src/libs.c
)

zephyr_library_sources_ifdef(CONFIG_LUA_PARSER
  ${LUA_DIR}/lcode.c
  ${LUA_DIR}/llex.c
  ${LUA_DIR}/lparser.c
)
zephyr_library_sources_ifndef(CONFIG_LUA_PARSER src/noparser.c)
zephyr_library_sources_ifdef(CONFIG_PICOLIBC src/numbers.c)

zephyr_library_sources_ifdef(CONFIG_LUA_LIB_COROUTINE ${LUA_DIR}/lcorolib.c)
zephyr_library_sources_ifdef(CONFIG_LUA_LIB_DEBUG ${LUA_DIR}/ldblib.c)
zephyr_library_sources_ifdef(CONFIG_LUA_LIB_MATH ${LUA_DIR}/lmathlib.c)
zephyr_library_sources_ifdef(CONFIG_LUA_LIB_STRING ${LUA_DIR}/lstrlib.c)
zephyr_library_sources_ifdef(CONFIG_LUA_LIB_TABLE ${LUA_DIR}/ltablib.c)
zephyr_library_sources_ifdef(CONFIG_LUA_LIB_UTF8 ${LUA_DIR}/lutf8lib.c)

# The function luaL_loadfilex() of Lua needs fopen(). src/files.c replaces it.
# Nothing calls the renamed original, thus the linker can remove it.
set_property(SOURCE ${LUA_DIR}/lauxlib.c APPEND PROPERTY
  COMPILE_DEFINITIONS luaL_loadfilex=lua_unused_loadfilex
)

# With a full heap, luaL_error() of Lua works with a text that does not exist. The
# function in src/error.c raises an error instead.
set_property(SOURCE ${LUA_DIR}/lauxlib.c APPEND PROPERTY
  COMPILE_DEFINITIONS lua_pushvfstring=lua_pushvfstring_or_throw
)

# With a full heap, a long text ends the script, although garbage uses the heap. The
# macro in this header needs the name of a variable in lauxlib.c.
file(STRINGS ${LUA_DIR}/lauxlib.c allocf_calls REGEX "= allocf\\(ud, ")
if(NOT allocf_calls)
  message(FATAL_ERROR "lauxlib.c has no call of allocf(). Update src/lauxlib_collect.h.")
endif()
set_property(SOURCE ${LUA_DIR}/lauxlib.c APPEND PROPERTY
  COMPILE_OPTIONS -include "${CMAKE_CURRENT_SOURCE_DIR}/src/lauxlib_collect.h"
)

# The search for patterns has its own limit for nested calls in lstrlib.c.
set_property(SOURCE ${LUA_DIR}/lstrlib.c APPEND PROPERTY
  COMPILE_DEFINITIONS MAXCCALLS=${CONFIG_LUA_MAX_C_CALLS}
)

if(CONFIG_LUA_STACK_CHECK OR CONFIG_LUA_INTERRUPT)
  zephyr_library_sources(src/limits.c)
  set_property(SOURCE ${LUA_DIR}/lstrlib.c APPEND PROPERTY
    COMPILE_OPTIONS -include "${CMAKE_CURRENT_SOURCE_DIR}/src/lstrlib_limits.h"
  )
endif()

if(CONFIG_LUA_GC_TRACE)
  set_property(SOURCE ${LUA_DIR}/lapi.c ${LUA_DIR}/lgc.c ${LUA_DIR}/lmem.c APPEND PROPERTY
    COMPILE_OPTIONS -include "${CMAKE_CURRENT_SOURCE_DIR}/src/gc_trace.h"
  )
  set_property(SOURCE ${LUA_DIR}/lgc.c APPEND PROPERTY
    COMPILE_DEFINITIONS BRIDLE_GC_TRACE_STEP
  )
endif()

if(CONFIG_LUA_STACK_CHECK)
  set_property(SOURCE
    ${LUA_DIR}/ldump.c
    ${LUA_DIR}/lparser.c
    ${LUA_DIR}/lundump.c
    APPEND PROPERTY
    COMPILE_OPTIONS -include "${CMAKE_CURRENT_SOURCE_DIR}/src/recursion_limits.h"
  )
endif()

if(CONFIG_LUA_INTERRUPT)
  set_property(SOURCE
    ${LUA_DIR}/lbaselib.c
    ${LUA_DIR}/ldblib.c
    ${LUA_DIR}/lmathlib.c
    ${LUA_DIR}/lstrlib.c
    ${LUA_DIR}/ltablib.c
    ${LUA_DIR}/lutf8lib.c
    APPEND PROPERTY
    COMPILE_OPTIONS -include "${CMAKE_CURRENT_SOURCE_DIR}/src/call_limits.h"
  )
  set_property(SOURCE ${LUA_DIR}/lcorolib.c APPEND PROPERTY
    COMPILE_OPTIONS -include "${CMAKE_CURRENT_SOURCE_DIR}/src/lcorolib_limits.h"
  )
  set_property(SOURCE ${LUA_DIR}/lvm.c APPEND PROPERTY
    COMPILE_OPTIONS -include "${CMAKE_CURRENT_SOURCE_DIR}/src/lvm_limits.h"
  )
endif()
