.. _tests-shields-grove-dual-button-dts-bindings:

Grove Dual Button Shield in a Rig
#################################

This integration test builds the shield of the :ref:`grove_dual_button_v1` in a
:ref:`rig <rigs4zephyr>` and checks both buttons in the final devicetree. The
compiler does the checks, so the test only has to be built:

* the first button is on the first signal of the socket, the second button on
  the second signal
* both are active low, with a pull-up
* each has the key code that was assigned to it
* both are part of the ``gpio-keys`` node of the board, if the board has one
* the input driver is enabled and has an instance for the buttons

The expected pins are written down per board, in the folder :file:`boards`. They
do not come from the socket, so a mistake in a socket is found, too.

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/shields/grove_dual_button/dts_bindings

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.
