.. _tests-subsys-telemetry-websocket:

Telemetry over a WebSocket
##########################

Test the WebSocket of the telemetry. The device and its reader are in the same
firmware, and the loopback interface connects them.

The tests check these points:

* The first message is hello, and each message of the telemetry is one message
  of the WebSocket.
* A second reader gets a clear refusal. The first reader does not notice it.
* The next reader can connect immediately after the end of the one before.
* A reader that hangs or that is silent does not delay the device, and it does
  not keep its place.
* The device sends the page compressed and complete. For the contents of the
  page, see :ref:`telemetry_check_page`.

.. table-from-tests-yaml::
