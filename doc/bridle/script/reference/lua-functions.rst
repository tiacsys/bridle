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

To enable a library, see :ref:`script_howto_lua_library`.

Each service can add a table, see :ref:`script_howto_service_functions`.

.. _`Lua manual`: https://www.lua.org/manual/5.5/manual.html#6
