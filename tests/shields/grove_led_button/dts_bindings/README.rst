.. _tests-shields-grove-led-button-dts-bindings:

Grove LED Button Shield in a Rig
################################

This integration test builds the shield of the :ref:`grove_button_led_v1` in a
:ref:`rig <rigs4zephyr>` and checks the LED and the button in the final devicetree. The
compiler does the checks, so the test only has to be built:

* the LED is on the first signal of the socket, active high
* the button is on the second signal, active low, with a pull-up
* the button has the key code that was assigned to it
* they are part of the ``gpio-leds`` and ``gpio-keys`` nodes of the board, if
  the board has them
* the LED and input drivers are enabled and have an instance for the module
* the aliases of the :ref:`grove_starter_rig` point to the module

The expected pins are written down per board, in the folder :file:`boards`. They
do not come from the socket, so a mistake in a socket is found, too.

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/shields/grove_led_button/dts_bindings

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.
