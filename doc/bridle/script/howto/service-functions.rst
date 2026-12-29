.. _script_howto_service_functions:

Make a service available to scripts
===================================

This guide adds the table ``heater`` with the functions ``get`` and ``set`` to
Lua. The code comes from the sample :ref:`script-tour-sample`. For a new application,
copy the sample :ref:`script-led-sample`, see :ref:`script_tutorial_own_binding`.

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
      :start-at: /* Lua ignores
      :end-before: static const luaL_Reg

#. List the functions and the constants, and register the table:

   .. literalinclude:: ../../../../samples/script/tour/src/heater_lua.c
      :language: c
      :start-at: static const luaL_Reg

   Without constants, use ``SCRIPT_LUA_LIB_DEFINE(heater, heater_funcs)``.

#. Add the file to the build only if the engine is enabled:

   .. code-block:: cmake

      target_sources_ifdef(CONFIG_SCRIPT_BACKEND_LUA app PRIVATE src/heater_lua.c)

#. Add a script that uses the service. Add this line to :file:`CMakeLists.txt`:

   .. code-block:: cmake

      bridle_script(scripts/hang.lua)

Obey these rules in the C functions:

* Do not wait. The engine cannot interrupt a C function.
* Do not call ``lua_yield()``. The engine then raises an error.
* Do not call ``lua_closethread()``. After an error in this coroutine, Lua runs its
  ``__close`` functions without the checks of the engine. If one of them is endless,
  neither a stop nor an abort ends the script.
* Use less than 1 KB of stack. If a function needs more, increase
  :kconfig:option:`CONFIG_LUA_STACK_RESERVE` and
  :kconfig:option:`CONFIG_SCRIPT_STACK_SIZE`.
* Check each argument. Lua ignores an argument that your function does not read. If
  you convert a number to a smaller C type, check its range before the conversion.
  With :kconfig:option:`CONFIG_LUA_INTEGER_64BIT`, a large integer changes in a
  conversion to ``int``. The file :file:`samples/script/led/src/led_lua.c` shows
  both checks.
* ``lua_Number`` is ``float`` by default. In a call with variable arguments, such as
  ``lua_pushfstring(L, "%f", x)``, cast it to ``double``. Else the compiler warns about
  ``-Wdouble-promotion``, and twister stops the build.
* Protect shared data. The functions run in the thread of the engine.
* If a function returns a userdata with a metatable, set the field ``__metatable``
  in it. Without this field, a script could set the finalizer ``__gc`` and prevent
  its end.

Let scripts wait for the service
********************************

A script waits with ``wait_until`` and a function that returns the state of the
service, for example ``pump.finished``. The code below comes from the same sample.

#. Write a function that starts the work and does not wait, and a function that
   returns the state:

   .. literalinclude:: ../../../../samples/script/tour/src/pump_lua.c
      :language: c
      :start-at: static int l_move
      :end-before: static const luaL_Reg

#. Call :c:func:`script_state_changed` after each change of the state. A callback of
   the service is a good place, so that the service itself does not know the engine.
   A zbus listener can call it too. zbus calls the observers of a channel one after
   the other, so an observer before your listener that blocks delays the report.

   .. literalinclude:: ../../../../samples/script/tour/src/pump_lua.c
      :language: c
      :start-at: /* A script that waits

   You can call this function from each thread and from interrupts. Without it, the
   script sees the change only at the next regular check, see
   :kconfig:option:`CONFIG_SCRIPT_LUA_CHECK_INTERVAL_MS`.

Obey these rules:

* A command changes the state before it returns. Directly after ``pump.move(5)``,
  ``pump.finished()`` must return false. If it returned the old state, a script would
  not wait for the end of the movement.
* If another thread executes the command, the command must still change the state
  itself. You need more only if that thread also changes this state, because it can
  report the end of an old command for the new one. Then give each command a number,
  and let the thread report the number of the last command that it completed. The
  work is complete only if this number is equal to the number of the last command that
  you sent. If the service rejects a command, do not count it. If one mutex protects
  the state, a check under this mutex can be enough instead:
  :file:`samples/script/led/src/led.c` drops the step of an old blinking this way.
* Change the state first, then call :c:func:`script_state_changed`.
* After a fault of the service, let the function that returns the state raise an
  error. Without the error, a script can wait forever. Keep the fault until the next
  command, because the engine can miss a short one.
* A thread of a service that changes the state needs a higher priority (a lower
  number) than the engine, see :kconfig:option:`CONFIG_SCRIPT_THREAD_PRIORITY`. Else
  a script that calculates delays this thread.
