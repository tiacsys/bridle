.. _tests-subsys-script:

Script Engine Testing
#####################

These tests run scripts and compare the output and the report of the engine. They
cover:

* the order of ``setup()``, ``main()`` and ``teardown()``
* the results done, failed, stopped, and aborted
* a stop and an abort at each time of a run
* scripts that try to prevent their end
* scripts that need too much memory or too much stack
* the functions of a service
* the calls of a listener
* functions that wait, run side by side, or run in the background
* the status of a script, also from an interrupt
* the modes of the garbage collection
* the trace, also with a slow console
* the prompt, also with the scripts that try to prevent their end
* the shell commands

.. code-block:: console

   $ west twister \
          --jobs 4 \
          --inline-logs \
          --testsuite-root bridle/tests/subsys/script
