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
     - Show all scripts of the firmware, mark the running script, and show the
       memory use.
   * - ``script start <name>``
     - Start a script. Only one script runs at a time.
   * - ``script stop``
     - Interrupt the script and run its ``teardown()``.
   * - ``script abort``
     - Interrupt the script and do not run its ``teardown()``.

The commands do not wait for the script. The output of the script and the report
come later, in the shell with the last ``script start``.

Report
******

.. code-block:: console

   error:7: attempt to perform arithmetic on a nil value (field 'high')
   script error: failed after 60 ms, highest memory use 13332 bytes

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
   * - ``stopped``
     - ``script stop`` ended the script.
   * - ``aborted``
     - ``script abort`` or the time limit for ``teardown()`` ended the script.
