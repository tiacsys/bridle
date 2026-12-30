.. _tests-subsys-telemetry-metrics:

Telemetry Metrics Testing
#########################

These tests read the groups ``kernel`` and ``script`` of the telemetry. They cover:

* the channels in the hello message
* a low CPU load for an idle device, and a high one for a busy device
* a CPU load that starts again with each reader
* the use and the peak of the system heap, also without a system heap
* the use and the peak of the heap of the scripts

.. code-block:: console

   $ west twister \
          --jobs 4 \
          --inline-logs \
          --testsuite-root bridle/tests/subsys/telemetry_metrics
