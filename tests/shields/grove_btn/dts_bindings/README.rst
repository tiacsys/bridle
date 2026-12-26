.. _tests-shields-grove-btn-dts-bindings:

Grove Button Shield in a Rig
############################

This integration test builds the shield of the :ref:`grove_button_shield` in a
:ref:`rig <rigs4zephyr>` and checks the button in the final devicetree. The
compiler does the checks, so the test only has to be built:

* the button is on the GPIO controller and pin of its socket
* it has the right active level, with and without ``invert``, and a pull-down
* it has the key code that was assigned to it
* it is part of the ``gpio-keys`` node of the board, if the board has one
* the input driver is enabled and has an instance for the button

The expected pin is written down per board, in the folder :file:`boards`. It
does not come from the socket, so a mistake in a socket is found, too.

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/shields/grove_btn/dts_bindings

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.
