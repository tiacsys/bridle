.. _tests-subsys-script-telemetry:

Script Events Testing
#####################

These tests run scripts and read the events from the telemetry service. They cover:

* the order and the times of the events of a run
* the error of a script
* a stop and an abort
* a script that prints more than the reader can take
* long texts, and texts that are not UTF-8
* the prompt
* a reader that connects during a run

.. code-block:: console

   $ west twister \
          --jobs 4 \
          --inline-logs \
          --testsuite-root bridle/tests/subsys/script_telemetry
