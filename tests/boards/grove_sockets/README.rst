.. _tests-boards-grove-sockets:

Typed Grove Sockets
###################

This integration test checks the typed Grove sockets of the
:ref:`boards <boards>` in Bridle. These boards describe each Grove connector
twice: as a typed socket for :ref:`rigs <rigs4zephyr>`, and as a
``seeed,grove-connector`` node for the older shields. The compiler compares
the two in the final devicetree, so the test only has to be built:

* both signals of a socket are on the same GPIO controller and pin as those
  of the older node
* the test covers all sockets of the board

A mistake that is in both descriptions is not found.

Build the test with:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/boards/grove_sockets

Do not use the option :code:`--cmake-only`: nothing would be compiled, and so
nothing would be checked.

To add a board, list its sockets and the older nodes in an overlay in the
folder :file:`boards`, and add the board to :file:`tests.yaml`. If a connector
of the board has two sockets, list the older node twice.
