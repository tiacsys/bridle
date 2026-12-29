# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# Compile a script with the compiler of this build. The name of the script is the
# name of the input file without its extension.
#
# Usage:
#   bridle_script_compile(<file> <output>)
function(bridle_script_compile file output)
  if(NOT CONFIG_SCRIPT_LUA_BYTECODE)
    message(FATAL_ERROR "bridle_script_compile needs CONFIG_SCRIPT_LUA_BYTECODE=y")
  endif()

  set(compiler ${CMAKE_BINARY_DIR}/bridle-luac/bridle-luac)
  set(strip "")
  if(CONFIG_SCRIPT_LUA_BYTECODE_STRIP)
    set(strip -s)
  endif()
  cmake_path(ABSOLUTE_PATH file BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})

  add_custom_command(
    OUTPUT ${output}
    COMMAND ${compiler} ${strip} ${file} ${output}
    DEPENDS ${file} bridle_luac ${compiler}
  )
endfunction()

# Put a script file into the firmware and register it. The name of the script is
# the name of the file without its extension. Without CONFIG_SCRIPT, the function
# does nothing.
#
# Without the parser of Lua, the build compiles the file first.
#
# Usage:
#   bridle_script(<file> [<file> ...])
function(bridle_script)
  if(NOT CONFIG_SCRIPT)
    return()
  endif()

  foreach(file IN LISTS ARGN)
    cmake_path(ABSOLUTE_PATH file BASE_DIRECTORY ${CMAKE_CURRENT_SOURCE_DIR})
    cmake_path(GET file STEM LAST_ONLY name)

    get_property(other GLOBAL PROPERTY "bridle_script_${name}")
    if(other)
      message(FATAL_ERROR
        "bridle_script: two files give a script with the name ${name}:\n"
        "  ${other}\n  ${file}"
      )
    endif()
    set_property(GLOBAL PROPERTY "bridle_script_${name}" ${file})

    # Different names can give the same C identifier, for example a-b and a_b.
    string(MD5 hash "${name}")
    string(SUBSTRING ${hash} 0 8 hash)
    string(MAKE_C_IDENTIFIER "script_file_${name}_${hash}" id)
    set(dir ${ZEPHYR_BINARY_DIR}/include/generated/bridle/script)

    file(CONFIGURE OUTPUT ${dir}/${id}.c @ONLY CONTENT [[
#include <zephyr/toolchain.h>

#include <bridle/script/script.h>

static const char text[] __aligned(4) = {
#include <bridle/script/@id@.inc>
};

SCRIPT_DEFINE(@id@, "@name@", text, sizeof(text));
]])
    set(content ${file})
    if(CONFIG_SCRIPT_LUA_BYTECODE AND NOT CONFIG_LUA_PARSER)
      set(content ${CMAKE_CURRENT_BINARY_DIR}/bridle_script/${id}/${name}.luac)
      file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/bridle_script/${id})
      bridle_script_compile(${file} ${content})
    endif()
    generate_inc_file_for_target(app ${content} ${dir}/${id}.inc)
    target_sources(app PRIVATE ${dir}/${id}.c)
  endforeach()
endfunction()
