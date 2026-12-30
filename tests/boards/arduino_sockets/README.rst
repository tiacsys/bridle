.. _tests-boards-arduino-sockets:

Typed Arduino Sockets
#####################

This integration test checks the typed Arduino sockets of the
:ref:`boards <boards>` in Bridle. These boards describe their Arduino header
twice: as a typed socket for :ref:`rigs <rigs4zephyr>`, and as an
``arduino-header-r3`` node for the older shields. The compiler compares the
two in the final devicetree, so the test only has to be built:

* all positions of the socket are on the same GPIO controller and pin as those
  of the older node
* I2C, SPI and UART of the socket are the controllers with the labels
  ``arduino_i2c``, ``arduino_spi`` and ``arduino_serial``

A mistake that is in both descriptions is not found. The ADC channels are not
checked.

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/boards/arduino_sockets

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.

To add a board, add it to :file:`tests.yaml`.
