.. _tests-shields-grove-sens-dts-bindings:

Grove Sensor Shields in a Rig
#############################

This integration test builds the :ref:`grove_sensor_shield` in a
:ref:`rig <rigs4zephyr>` and checks the sensors in the final devicetree. The
compiler does the checks, so the test only has to be built:

* each sensor is on the I2C controller of its socket, and both are enabled
* it has the address the module is delivered with, or the one that was assigned
* two sensors with the same default address get different ones
* the sensor driver is enabled and has an instance for each sensor

The expected I2C controllers are written down per board, in the folder
:file:`boards`. They do not come from the socket, so a mistake in a socket is
found, too.

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/shields/grove_sens/dts_bindings

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.
