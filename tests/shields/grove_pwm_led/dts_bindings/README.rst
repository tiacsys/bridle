.. _tests-shields-grove-pwm-led-dts-bindings:

Grove PWM LED Shield in a Rig
#############################

This integration test builds the shield ``grove_pwm_led`` of the
:ref:`grove_led_shield` in a :ref:`rig <rigs4zephyr>` and checks the LEDs in the
final devicetree. The rig ``lotus_pwm_led`` has the shield twice. The compiler does
the checks, so the test only has to be built:

* each LED is on the PWM controller and channel of its socket
* its pin is switched to the PWM controller, and the other pin of the socket is not
* it has a period of 20 ms
* the PWM controller is enabled
* the LEDs are enabled, although the overlay of the test disables the PWM LEDs of
  the board, as some samples do
* the LED driver is enabled by the rig and has an instance for the LEDs

The expected channels and pins are written down per board, in the folder
:file:`boards`. They do not come from the socket, so a mistake in a socket is found,
too.

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/shields/grove_pwm_led/dts_bindings

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.
