.. _script_reference_commands:

Shell commands
==============

The option :kconfig:option:`CONFIG_SCRIPT_SHELL` adds these commands. It is on if
the shell is enabled.

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Command
     - Effect
   * - ``script list``
     - Show all scripts, mark the running script, and show the memory use. With
       :kconfig:option:`CONFIG_SCRIPT_FS`, it also shows the source of each
       script.
   * - ``script log``
     - Show the record of the runs, with :kconfig:option:`CONFIG_SCRIPT_LOG`,
       see :ref:`script_howto_log`.
   * - ``script start <name> [<parameter>=<value> ...]``
     - Start a script. Only one script runs at a time. The values are for the
       parameters of the script, see :ref:`script_howto_params`.
   * - ``script stop``
     - Interrupt the script and run its ``teardown()``.
   * - ``script abort``
     - Interrupt the script and do not run its ``teardown()``.
   * - ``script status``
     - Show the phase, the line of each function that runs side by side, and the memory
       use. Needs :kconfig:option:`CONFIG_SCRIPT_STATUS`, which is on by default.
   * - ``script trace on``, ``script trace off``
     - Print the number of each line before it runs. The setting stays for the next
       scripts. Needs :kconfig:option:`CONFIG_SCRIPT_TRACE`.
   * - ``script repl``, ``script repl <name>``
     - Open a prompt for Lua, see :ref:`script_howto_prompt`. With a name, first load
       this script: its lines outside of functions run at once. Needs :kconfig:option:`CONFIG_SCRIPT_REPL`.

With :kconfig:option:`CONFIG_SCRIPT_FS`, ``script list`` shows the sources:

.. code-block:: console

   blink (firmware, hidden by a file)
   blink (file)

``script start`` uses the file if there is one. The tab key completes only the
names of the scripts of the firmware.

The commands do not wait for the script. The output of the script and the report
come later, in the shell that started the script. For scripts that the firmware starts,
enable :kconfig:option:`CONFIG_SCRIPT_PRINTK` or register a listener.

Status
******

.. code-block:: console

   uart:~$ script status
   script cycle: main
     line 21: waits in parallel
     line 7: waits in sleep
     line 16: waits in wait_until
   garbage collection: 1 complete, longest pause 362 us
   memory: 17000 of 32768 bytes used, highest use 17000 bytes

The first line shows the phase: ``load``, ``setup``, ``main``, ``teardown`` or
``prompt``. In the
phase ``load``, the engine runs the lines outside of all functions. The text ``must
end`` follows after a stop or an abort, until the script ends.

Then comes one line for each function that runs side by side:

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Text
     - Meaning
   * - ``waits in sleep``, ``waits in wait_until``, ``waits in parallel``, ``waits in join``
     - The function waits in this line.
   * - ``waits in start``
     - The function did not start yet.
   * - ``calculates``
     - The function runs. The line can be 1000 instructions old.
   * - ``C function``
     - The function has no line, because it is a function of a service.

The line ``garbage collection`` shows the number of complete collections and the longest
time that a collection delayed the script, see :ref:`script_howto_garbage_collection`.

Report
******

.. code-block:: console

   error:7: attempt to perform arithmetic on a nil value (field 'high')
   script error: failed after 60 ms, highest memory use 14000 bytes

The first line shows the name of the script, the line number, and the message. It
comes only after an error. The second line shows one of these results:

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Result
     - Reason
   * - ``done``
     - The script reached its end.
   * - ``failed``
     - The script or its ``teardown()`` had an error.
   * - ``refused``
     - A value of the start does not fit the parameters of the script, see
       :ref:`script_howto_params`.
   * - ``stopped``
     - ``script stop`` ended the script, or it came during ``teardown()``.
   * - ``aborted``
     - ``script abort`` or the time limit for ``teardown()`` ended the script.

If several reasons apply, the order is ``aborted``, ``refused``, ``failed``,
``stopped``.
