.. _tests-shields-grove-led-dts-bindings:

Grove LED Shield in a Rig
#########################

This integration test builds the shield ``grove_led`` of the
:ref:`grove_led_shield` in a :ref:`rig <rigs4zephyr>` and checks the LED in the final devicetree. The
compiler does the checks, so the test only has to be built:

* the LED is on the GPIO controller and pin of its socket
* it has the right active level, with and without ``invert``
* it is part of the ``gpio-leds`` node of the board, if the board has one
* the LED driver is enabled and has an instance for the LED

The expected pin is written down per board, in the folder :file:`boards`. It
does not come from the socket, so a mistake in a socket is found, too.

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/shields/grove_led/dts_bindings

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.
