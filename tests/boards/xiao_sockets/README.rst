.. _tests-boards-xiao-sockets:

Typed XIAO Sockets
##################

This integration test checks the typed XIAO sockets of the
:ref:`boards <boards>` in Bridle. The compiler does the checks in the final
devicetree, so the test only has to be built:

* all positions of the socket are on the same GPIO controller and pin as those
  of the ``seeed,xiao-gpio`` node, which the older shields use
* D1 and D2 are on the ADC channel of their pin, and the board has the pin setting
  for it
* the controllers of the buses are on the pins that the connector type expects

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/boards/xiao_sockets

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.

To add a board, add it to :file:`tests.yaml`.
