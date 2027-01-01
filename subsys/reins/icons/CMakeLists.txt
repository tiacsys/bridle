# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# All icons of the image, from Reins, from the app and from other modules. They are only known at
# the end of the configuration, so this target collects them for the generator expressions below.
add_custom_target(reins_icon_list)
set_target_properties(reins_icon_list PROPERTIES REINS_ICONS "" REINS_ICON_FILES "")

# Add icons to the image:
#
#   reins_icons([SYMBOLS <icon>...] [COLOR <icon>...] [SIZES SMALL LARGE | LAUNCHER])
#
# An icon is a name of the library, or the path of an SVG file. The C code includes reins_icons.h
# and gets symbol_<name> or icon_<name>. Without SIZES, the icons are small. LAUNCHER is for the icon
# of an app: it has the size that the launcher of this image shows, and no picture without one.
function(reins_icons)
  cmake_parse_arguments(PARSE_ARGV 0 arg "LAUNCHER" "" "SYMBOLS;COLOR;SIZES")
  if(DEFINED arg_UNPARSED_ARGUMENTS)
    message(FATAL_ERROR "reins_icons: put SYMBOLS, COLOR, SIZES or LAUNCHER before ${arg_UNPARSED_ARGUMENTS}")
  endif()
  if(arg_LAUNCHER)
    if(DEFINED arg_SIZES)
      message(FATAL_ERROR "reins_icons: LAUNCHER selects the size, so leave out SIZES")
    elseif(CONFIG_REINS_APP_LAUNCHER_PAGE_MAIN_GRID)
      set(arg_SIZES LARGE)
    elseif(CONFIG_REINS_APP_LAUNCHER)
      # Also for a launcher page of the product
      set(arg_SIZES SMALL)
    endif()
  elseif(NOT DEFINED arg_SIZES)
    set(arg_SIZES SMALL)
  endif()
  foreach(size ${arg_SIZES})
    if(NOT size MATCHES "^(SMALL|LARGE)$")
      message(FATAL_ERROR "reins_icons: the size ${size} does not exist, use SMALL or LARGE")
    endif()
  endforeach()
  string(TOLOWER "${arg_SIZES}" sizes)
  list(JOIN sizes "," sizes)

  foreach(kind SYMBOLS COLOR)
    if(kind STREQUAL "SYMBOLS")
      set(library material)
      set(prefix symbol)
    else()
      set(library fluent)
      set(prefix icon)
    endif()
    foreach(icon ${arg_${kind}})
      if(icon MATCHES "\\.svg$")
        get_filename_component(file "${icon}" ABSOLUTE)
        set(help "")
      else()
        set(folder ${ZEPHYR_BRIDLE_MODULE_DIR}/subsys/reins/icons/${library})
        set(file ${folder}/${icon}.svg)
        file(GLOB names RELATIVE ${folder} ${folder}/*.svg)
        string(REPLACE ".svg" "" names "${names}")
        list(JOIN names ", " names)
        string(CONCAT help "\nReins has: ${names}.\n"
          "For another one, name an SVG file of your own, or get it from the library:\n"
          "  ${ZEPHYR_BRIDLE_MODULE_DIR}/scripts/reins/icons.py fetch ${library} ${icon} "
          "-o <folder of your app>")
      endif()
      if(NOT EXISTS ${file})
        message(FATAL_ERROR "reins_icons: there is no icon \"${icon}\" (${file}).${help}")
      endif()
      get_filename_component(name ${file} NAME_WLE)
      string(MAKE_C_IDENTIFIER "${prefix}_${name}" name)
      set_property(TARGET reins_icon_list APPEND PROPERTY REINS_ICONS "${name}|${sizes}|${file}")
      set_property(TARGET reins_icon_list APPEND PROPERTY REINS_ICON_FILES "${file}")
    endforeach()
  endforeach()
endfunction()

set(script ${ZEPHYR_BRIDLE_MODULE_DIR}/scripts/reins/icons.py)
set(list ${CMAKE_CURRENT_BINARY_DIR}/icons.txt)
set(header ${CMAKE_CURRENT_BINARY_DIR}/include/reins_icons.h)
set(source ${CMAKE_CURRENT_BINARY_DIR}/reins_icons.c)
file(MAKE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/include)

set(options)
if(CONFIG_REINS_ICONS)
  set(options
    --lvgl ${ZEPHYR_LVGL_MODULE_DIR}
    --small ${CONFIG_REINS_ICON_SMALL}
    --large ${CONFIG_REINS_ICON_LARGE}
    --align ${CONFIG_LV_DRAW_BUF_STRIDE_ALIGN}
    )
  execute_process(
    COMMAND ${PYTHON_EXECUTABLE} -c "import lz4, PIL, png, resvg_py"
    RESULT_VARIABLE result
    ERROR_VARIABLE error
    OUTPUT_QUIET
    )
  if(NOT result EQUAL 0)
    message(FATAL_ERROR
      "Reins makes its icons from SVG files, and a Python package for that is missing:\n${error}\n"
      "Install the packages, or disable CONFIG_REINS_ICONS:\n"
      "  ${PYTHON_EXECUTABLE} -m pip install -r"
      " ${ZEPHYR_BRIDLE_MODULE_DIR}/zephyr/requirements-reins.txt")
  endif()
endif()

set(icons "$<TARGET_PROPERTY:reins_icon_list,REINS_ICONS>")
file(GENERATE OUTPUT ${list} CONTENT "$<JOIN:${icons},\n>\n")
add_custom_command(
  OUTPUT ${source} ${header}
  COMMAND ${PYTHON_EXECUTABLE} ${script} build --list ${list} --source ${source} --header ${header}
    ${options}
  DEPENDS ${script} $<$<BOOL:${CONFIG_REINS_ICONS}>:${ZEPHYR_LVGL_MODULE_DIR}/scripts/LVGLImage.py> ${list} "$<TARGET_PROPERTY:reins_icon_list,REINS_ICON_FILES>"
  COMMENT "Making the icons of Reins"
  VERBATIM
  )
add_custom_target(reins_icons_generated DEPENDS ${source} ${header})
add_dependencies(zephyr_generated_headers reins_icons_generated)
zephyr_include_directories(${CMAKE_CURRENT_BINARY_DIR}/include)

zephyr_library_named(reins_icons)
zephyr_library_sources(${source})
