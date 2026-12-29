.. _script_reference_lua:

Functions in a script
=====================

Functions that the engine calls
*******************************

All of these functions are optional.

.. list-table::
   :header-rows: 1
   :widths: 20 80

   * - Function
     - Call
   * - ``setup()``
     - Before ``main()``. If ``setup()`` has an error, ``main()`` does not run. A
       script with ``setup()`` needs ``main()``.
   * - ``main()``
     - After ``setup()``.
   * - ``teardown()``
     - After the end, after an error, and after a stop. Not after an abort. The
       time limit is :kconfig:option:`CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS`.

The engine first runs the lines outside of all functions. A short script needs
only such lines. If it needs ``teardown()``, define this function at the top.

Functions that a script can call
********************************

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Name
     - Difference from the `Lua manual`_
   * - ``print(...)``
     - The text goes to the shell or to the console, with the name of the script.
   * - ``setmetatable(t, mt)``
     - Raises an error if ``mt`` has the field ``__gc``.
   * - ``collectgarbage(...)``
     - Restricted if the mode is not automatic, see
       :ref:`script_howto_garbage_collection`.
   * - ``dofile``, ``load``, ``loadfile``, ``require``
     - Not available.
   * - other functions of the base library
     - None.
   * - ``string``
     - ``string.dump`` is not available.
   * - ``table``, ``math``
     - None.
   * - ``utf8``, ``coroutine``
     - None. Off by default.
   * - ``debug``
     - Off by default. Only ``getinfo`` and ``traceback`` are available.
       ``getinfo`` does not accept the option ``L`` for another coroutine.

Functions that wait
*******************

Times are in seconds. They can have a fraction.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Function
     - Effect
   * - ``sleep(seconds)``
     - Wait for at least this time.
   * - ``wait_until(condition)``
     - Wait until the function ``condition`` returns true.
   * - ``wait_until(condition, {timeout = seconds})``
     - The same. After this time, raise an error.
   * - ``parallel(f, g, ...)``
     - Run the functions side by side and wait until all of them end. If one has an
       error, end the others and raise the error.
   * - ``spawn(f)``
     - Run the function in the background and return a handle. The function starts at
       the next wait. An error in the function ends the script.
   * - ``handle:join()``
     - Wait until the function ends.
   * - ``handle:cancel()``
     - End the function where it waits.
   * - ``handle:finished()``
     - Return true if the function ended, also after ``cancel()``.

These rules apply:

* A condition cannot call a function that waits. The same applies to functions that
  a library calls, for example in ``table.sort``.
* A coroutine of the script cannot wait. ``coroutine.resume`` and
  ``coroutine.close`` do not accept the coroutine of a function that the engine runs.
* At the end of the outer lines, of ``setup()``, of ``main()`` and of
  ``teardown()``, all their background functions end too.
* At most :kconfig:option:`CONFIG_SCRIPT_LUA_MAX_STRANDS` functions run at the same
  time. The function that calls ``parallel`` or ``spawn`` counts too.
* If the engine ends a function, a variable with the attribute ``close`` does not run
  its ``__close`` function.

For examples, see :ref:`script_howto_wait`.

To enable a library, see :ref:`script_howto_lua_library`.

Each service can add a table, see :ref:`script_howto_service_functions`.

.. _`Lua manual`: https://www.lua.org/manual/5.5/manual.html#6
