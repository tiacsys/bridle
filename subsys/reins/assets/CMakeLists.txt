# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# All assets of the image. This works like the icons in ../icons.
add_custom_target(reins_asset_list)
set_target_properties(reins_asset_list PROPERTIES REINS_ASSETS "" REINS_ASSET_FILES "")

# Add large pictures to the image:
#
#   reins_assets(<file>... [SIZE <width>x<height>])
#
# Each file is a PNG, JPEG or SVG file. The C code includes reins_assets.h and gets asset_<name>.
# Without SIZE, a picture is as large as the display. If it has another shape, its edges are cut off.
function(reins_assets)
  cmake_parse_arguments(PARSE_ARGV 0 arg "" "SIZE" "")
  if(DEFINED arg_SIZE)
    set(size ${arg_SIZE})
  else()
    dt_chosen(display PROPERTY "zephyr,display")
    if(DEFINED display)
      dt_prop(width PATH ${display} PROPERTY width)
      dt_prop(height PATH ${display} PROPERTY height)
    endif()
    set(size ${width}x${height})
    if(NOT CONFIG_REINS_ASSETS)
      # There are no pictures, and maybe also no display.
      set(size 1x1)
    elseif(size STREQUAL "x")
      message(FATAL_ERROR "reins_assets: there is no zephyr,display to take the size from, so add SIZE")
    endif()
  endif()
  if(NOT size MATCHES "^[1-9][0-9]*x[1-9][0-9]*$")
    message(FATAL_ERROR "reins_assets: the size is \"${size}\", but has to be like 320x240")
  endif()

  foreach(asset ${arg_UNPARSED_ARGUMENTS})
    get_filename_component(file "${asset}" ABSOLUTE)
    if(NOT file MATCHES "\\.(png|jpg|jpeg|svg)$")
      message(FATAL_ERROR "reins_assets: ${file} is not a .png, .jpg, .jpeg or .svg file")
    elseif(NOT EXISTS "${file}")
      message(FATAL_ERROR "reins_assets: there is no file ${file}")
    endif()
    get_filename_component(name "${file}" NAME_WLE)
    string(MAKE_C_IDENTIFIER "asset_${name}" name)
    set_property(TARGET reins_asset_list APPEND PROPERTY REINS_ASSETS "${name}|${size}|${file}")
    set_property(TARGET reins_asset_list APPEND PROPERTY REINS_ASSET_FILES "${file}")
  endforeach()
endfunction()

set(script ${ZEPHYR_BRIDLE_MODULE_DIR}/scripts/reins/assets.py)
set(list ${CMAKE_CURRENT_BINARY_DIR}/assets.txt)
set(header ${CMAKE_CURRENT_BINARY_DIR}/include/reins_assets.h)
set(source ${CMAKE_CURRENT_BINARY_DIR}/reins_assets.c)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/include)

# The product copies this folder to its file system.
get_filename_component(files ${PROJECT_BINARY_DIR}/../reins_assets ABSOLUTE)
set(stamp)
if(CONFIG_REINS_ASSETS_FILES)
  # If somebody deletes the folder, the build makes it again.
  set(stamp ${files}/.complete)
else()
  file(REMOVE_RECURSE ${files})
endif()

set(options)
if(CONFIG_REINS_ASSETS)
  set(options --lvgl ${ZEPHYR_LVGL_MODULE_DIR} --align ${CONFIG_LV_DRAW_BUF_STRIDE_ALIGN})
  if(CONFIG_REINS_ASSETS_FILES)
    list(APPEND options --files ${files})
  endif()
  if(CONFIG_REINS_ASSETS_SIM)
    list(APPEND options --sim)
  endif()
  execute_process(
    COMMAND ${PYTHON_EXECUTABLE} -c "import lz4, PIL, png, resvg_py"
    RESULT_VARIABLE result
    ERROR_VARIABLE error
    OUTPUT_QUIET
    )
  if(NOT result EQUAL 0)
    message(FATAL_ERROR
      "Reins makes the pictures of the pages, and a Python package for that is missing:\n${error}\n"
      "Install the packages, or disable CONFIG_REINS_ASSETS:\n"
      "  ${PYTHON_EXECUTABLE} -m pip install -r"
      " ${ZEPHYR_BRIDLE_MODULE_DIR}/zephyr/requirements-reins.txt")
  endif()
endif()

set(assets "$<TARGET_PROPERTY:reins_asset_list,REINS_ASSETS>")
file(GENERATE OUTPUT ${list} CONTENT "$<JOIN:${assets},\n>\n")
add_custom_command(
  OUTPUT ${source} ${header} ${stamp}
  COMMAND ${PYTHON_EXECUTABLE} ${script} build --list ${list} --source ${source} --header ${header}
    ${options}
  DEPENDS ${script} $<$<BOOL:${CONFIG_REINS_ASSETS}>:${ZEPHYR_LVGL_MODULE_DIR}/scripts/LVGLImage.py> ${ZEPHYR_BRIDLE_MODULE_DIR}/scripts/reins/icons.py ${list}
    "$<TARGET_PROPERTY:reins_asset_list,REINS_ASSET_FILES>"
  COMMENT "Making the assets of Reins"
  VERBATIM
  )
add_custom_target(reins_assets_generated DEPENDS ${source} ${header})
add_dependencies(zephyr_generated_headers reins_assets_generated)
zephyr_include_directories(${CMAKE_CURRENT_BINARY_DIR}/include)

zephyr_library_named(reins_assets)
zephyr_library_sources(${source})
zephyr_library_include_directories(.)
zephyr_library_sources_ifdef(CONFIG_REINS_ASSETS_SIM reins_assets_sim.c)
