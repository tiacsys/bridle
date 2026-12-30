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
     - After ``setup()``. A script with ``params`` needs it.
   * - ``teardown()``
     - After the end, after an error, and after a stop. Not after an abort. The
       time limit is :kconfig:option:`CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS`.

The engine first runs the lines outside of all functions. A short script needs
only such lines. If it needs ``teardown()``, define this function at the top.

The name ``params`` is for the parameters of a script, see
:ref:`script_howto_params`.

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
   * - ``coroutine``
     - Not available. Use ``parallel`` and ``spawn``.
   * - other functions of the base library
     - None.
   * - ``string``
     - ``string.dump`` is not available.
   * - ``table``, ``math``
     - None.
   * - ``utf8``
     - None. Off by default.
   * - ``debug``
     - Off by default. Only ``getinfo`` and ``traceback`` are available.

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
* At the end of the outer lines, of ``setup()``, of ``main()`` and of
  ``teardown()``, all their background functions end too.
* At most :kconfig:option:`CONFIG_SCRIPT_LUA_MAX_STRANDS` functions run at the same
  time. The function that calls ``parallel`` or ``spawn`` counts too.
* If the engine ends a function, a variable with the attribute ``close`` does not run
  its ``__close`` function.

For examples, see :ref:`script_howto_wait`.

.. _script_lua_functions_timers:

Timers
******

With :kconfig:option:`CONFIG_SCRIPT_LUA_TIMER`, on by default, a script has the table
``timer``. A timer runs once.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Function
     - Effect
   * - ``timer.start(seconds)``
     - Start a time and return a handle. The time counts from this call.
   * - ``handle:join()``
     - Wait until the time is over. Return how late the call was, in seconds, or 0.
   * - ``handle:cancel()``
     - End the timer. A function that waits in ``join()`` continues.
   * - ``handle:finished()``
     - Return true if the time is over, also after ``cancel()``.

These rules apply to ``join()``:

* The script is late if the time was over before the call. A call that waits returns
  0, also if another function blocks the engine past the end of the time.
* The precision is one tick of the system clock, thus a call right after the end can
  already warn.
* The first late call prints a warning in the same way as ``print``, and the script
  continues. The warning has the line of the call, for example:

  .. code-block:: none

     timer:8: warning: timer of 0.1 s expired 0.41 s before join()

  A compiled script without line numbers shows only its name.
* After the first call has returned, later calls do not warn and return the same
  value.
* After ``cancel()``, ``join()`` does not warn. It returns 0, or the value of an
  earlier call.
* Other functions of the script run during the call.
* A condition and a library function cannot call it.

A condition can call ``finished()``. The engine checks such a condition only every
:kconfig:option:`CONFIG_SCRIPT_LUA_CHECK_INTERVAL_MS`. To wait for a timer, use
``join()``.

To enable a library, see :ref:`script_howto_lua_library`.

Each service can add a table, see :ref:`script_howto_service_functions`.

.. _`Lua manual`: https://www.lua.org/manual/5.5/manual.html#6
