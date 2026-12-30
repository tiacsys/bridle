.. _tests-shields-grove-base-dts-bindings:

Grove Base Shields in a Rig
###########################

This integration test builds the :ref:`grove_base_shield_rig` in
:ref:`rigs <rigs4zephyr>` and checks the modules on them in the final devicetree.
The compiler does the checks, so the test only has to be built:

* A Dual Button, which uses both signals, is on the right pins of the Arduino
  header. Neighboring sockets share a pin, so there are two rigs for each
  shield, and each of them has buttons in every second socket.
* The I2C sensors are on the I2C controller of the Arduino header.

The expected pins are written down in the overlay of each rig. They do not come
from the shield, so a mistake in the shield is found.

PWM and ADC are not built, because no board with an Arduino socket offers enough
of them yet. The tests of ``rigc`` check that they are on the same pins as GPIO.

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/shields/grove_base/dts_bindings

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.
