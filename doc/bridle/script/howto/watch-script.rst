.. _script_howto_watch:

See what a script does
======================

See the current line
********************

Enter ``script status`` while a script runs. This is :file:`cycle.lua` of the
sample :ref:`script-tour-sample`:

.. code-block:: console

   uart:~$ script status
   script cycle: main
     line 21: waits in parallel
     line 7: waits in sleep
     line 16: waits in wait_until
   garbage collection: 1 complete, longest pause 362 us
   memory: 17000 of 32768 bytes used, highest use 17000 bytes

``main()`` waits in line 21 for two functions. One of them sleeps, for example
in line 7, the other one waits for the pump. If a script hangs, the status shows where:

.. code-block:: console

   uart:~$ script status
   script hang: main
     line 8: calculates
   garbage collection: 1 complete, longest pause 362 us
   memory: 15000 of 32768 bytes used, highest use 15000 bytes

If a C function of a service blocks, the script is perhaps already some lines after the
line in the status.

:ref:`script_reference_commands` describes all texts.

See each line
*************

#. Enable :kconfig:option:`CONFIG_SCRIPT_TRACE` and build again.

#. Switch the trace on, before or during a script:

   .. code-block:: console

      uart:~$ script trace on
      uart:~$ script start hello
      [hello] trace: line 4
      [hello] Hello from Lua

#. Switch it off with ``script trace off``.

The script waits while the console prints. A script that calculates becomes much
slower, but no line is missing. A timeout can then expire too early.

``script stop`` and ``script abort`` also work with a slow console. They do not work if
the console never continues, for example because of flow control.

A slow console can use all the time of ``teardown()``. Then the engine switches the
trace off, and ``teardown()`` gets the same time again.

A condition of ``wait_until`` also prints its lines at each check.

Save flash
**********

Both options are for the search for errors. Without them, ``script stop`` and ``script
abort`` work in the same way. To disable the status, set
:kconfig:option:`CONFIG_SCRIPT_STATUS` to ``n``. The trace is off by default.
