.. _script_howto_end_script:

End a script that hangs
=======================

#. Find the name of the running script:

   .. code-block:: console

      uart:~$ script list

#. Stop the script. The engine interrupts it and runs its function
   ``teardown()``:

   .. code-block:: console

      uart:~$ script stop
      [hang] power	0
      script hang: stopped after 1000 ms, highest memory use 14892 bytes

#. If ``teardown()`` hangs too, wait. The engine aborts it after 5 seconds. The
   option :kconfig:option:`CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS` changes this limit.

#. If ``teardown()`` must not run, abort the script:

   .. code-block:: console

      uart:~$ script abort
      script hang: aborted after 2000 ms, highest memory use 14892 bytes

   .. warning::

      After an abort, outputs keep their last state. For example, a heater stays
      on.

From C code, call :c:func:`script_stop` or :c:func:`script_abort`. If the function returns
0, the report never says ``done``. If it returns an error, the script already ended.

If the script does not end, a C function waits for something. The engine cannot interrupt a
C function. Correct this function. It belongs to one of these:

* a service, see :ref:`script_howto_service_functions`
* a listener, for example for the output or for each ``print``, see
  :c:struct:`script_listener`
