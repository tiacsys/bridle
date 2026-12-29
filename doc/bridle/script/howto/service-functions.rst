.. _script_howto_service_functions:

Make a service available to scripts
===================================

This guide adds the table ``heater`` with the functions ``get`` and ``set`` to
Lua. The code comes from the sample :ref:`script-tour-sample`.

#. Enable :kconfig:option:`CONFIG_SCRIPT` in :file:`prj.conf`.

#. Create a new file for the functions, for example :file:`heater_lua.c`. The
   service itself stays without Lua code.

#. Include the header:

   .. literalinclude:: ../../../../samples/script/tour/src/heater_lua.c
      :language: c
      :start-at: #include <bridle/script/lua.h>
      :end-at: #include "heater.h"

#. Write a C function for each Lua function. If an argument is wrong, raise an
   error:

   .. literalinclude:: ../../../../samples/script/tour/src/heater_lua.c
      :language: c
      :start-at: static int l_set
      :end-before: static const luaL_Reg

#. List the functions and the constants, and register the table:

   .. literalinclude:: ../../../../samples/script/tour/src/heater_lua.c
      :language: c
      :start-at: static const luaL_Reg

   Without constants, use ``SCRIPT_LUA_LIB_DEFINE(heater, heater_funcs)``.

#. Add the file to the build only if the engine is enabled:

   .. code-block:: cmake

      target_sources_ifdef(CONFIG_SCRIPT_BACKEND_LUA app PRIVATE src/heater_lua.c)

#. Add a script that uses the service. Write this line to
   :file:`CMakeLists.txt`:

   .. code-block:: cmake

      bridle_script(scripts/hang.lua)

Obey these rules in the C functions:

* Do not wait. The engine cannot interrupt a C function.
* Use less than 1 KB of stack. If a function needs more, increase
  :kconfig:option:`CONFIG_LUA_STACK_RESERVE` and
  :kconfig:option:`CONFIG_SCRIPT_STACK_SIZE`.
* Protect shared data. The functions run in the thread of the engine.
* If a function returns a userdata with a metatable, set the field ``__metatable``
  in it. Without this field, a script could set the finalizer ``__gc`` and prevent
  its end.
