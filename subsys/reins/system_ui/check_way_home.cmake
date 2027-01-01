# SPDX-FileCopyrightText: 2026 TiaC Systems
# SPDX-License-Identifier: Apache-2.0

# Warn if the user can touch the display, but cannot leave a page that has no button for
# it. A key for back is enough, because it leads home in the end.

if(NOT CONFIG_REINS_TOUCH OR CONFIG_REINS_STATUS_BAR_CONTROL_HOME OR CONFIG_REINS_STATUS_BAR_CONTROL_BACK)
  return()
endif()

set(way_home_codes)
file(STRINGS ${ZEPHYR_BRIDLE_MODULE_DIR}/include/bridle/dt-bindings/reins/action.h way_home_lines
     REGEX "^#define REINS_ACTION_(BACK|HOME) ")
foreach(line ${way_home_lines})
  string(REGEX MATCH "0x[0-9a-fA-F]+" code "${line}")
  math(EXPR code "${code}")
  list(APPEND way_home_codes ${code})
endforeach()

if(CONFIG_REINS_INPUT)
  dt_comp_path(nodes COMPATIBLE "bridle,reins-actions")
  foreach(node ${nodes})
    dt_node_has_status(enabled PATH ${node} STATUS okay)
    if(NOT enabled)
      continue()
    endif()
    foreach(property key-actions rel-actions abs-actions)
      dt_prop(actions PATH ${node} PROPERTY ${property})
      foreach(action ${actions})
        if(action IN_LIST way_home_codes)
          return()
        endif()
      endforeach()
    endforeach()
  endforeach()
endif()

# A test reads this, because it cannot see the output of CMake.
set_property(GLOBAL PROPERTY REINS_WARNED_NO_WAY_HOME TRUE)
message(WARNING
  "The device has a touch panel, but no way to the home page. Enable "
  "CONFIG_REINS_STATUS_BAR_CONTROL_HOME, or map a key to REINS_ACTION_HOME in the devicetree."
)
