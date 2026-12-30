.. _tests-boards-pico-sockets:

Typed Raspberry Pi Pico Sockets
###############################

This integration test checks the typed Pico sockets of the
:ref:`boards <boards>` in Bridle. The compiler does the checks in the final
devicetree, so the test only has to be built:

* all positions of the socket are on the same GPIO controller and pin as those
  of the ``raspberrypi,pico-header-r3`` node, which the older shields use
* each position has the PWM channel, the PWM pin setting and the ADC channel of
  its pin
* the controllers of the buses are on the pins that the names of the buses say

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/boards/pico_sockets

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.

To add a board, add it to :file:`tests.yaml`.
