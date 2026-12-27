.. _snippet-reins-shell:

Shell commands of Reins in the simulator (reins-shell)
######################################################

Overview
********

This snippet enables the :ref:`shell commands of Reins <reins_shell_commands>`, and connects the shell with the terminal in which the simulator runs.
The log also goes through the shell, so that both can share the terminal.

:ref:`Stories <reins_test_workflow>` need it, and you can use it to try the commands yourself.
Combine it with :ref:`snippet-reins-sim` for an app with a display:

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -S reins-shell -t run <your app>

It only works with the boards ``native_sim`` (32-bit) and ``native_sim/native/64`` (64-bit).
