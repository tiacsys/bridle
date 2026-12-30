.. _tests-subsys-rpc-tcp:

RPC over TCP Testing
####################

The device and its client are in the same firmware, and the loopback interface connects
them. The tests cover:

* messages in small pieces, and many messages in one piece
* a wrong length, a web page, random data, and a connection that sends nothing
* a method that runs much longer than the client waits for an answer
* a second client, and more connections than places
* a connection that breaks after each byte of a message: the session continues, and each call
  runs exactly once
* a client that comes back while a method runs
* a client that does not read, or that does not wait after its goodbye
* other threads that need the CPU for a long time
* an address of the device that the server does not use
* the same over IPv6

.. code-block:: console

   $ west twister \
          --jobs 4 \
          --inline-logs \
          --testsuite-root bridle/tests/subsys/rpc_tcp
