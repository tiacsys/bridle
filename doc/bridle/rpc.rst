.. _rpc:

RPC service
###########

With the RPC service, a program calls functions of a device and gets their results. For
example, a program on a PC sets the target of a heater, starts a script and reads a state.
RPC means "remote procedure call".

.. warning::

   The RPC service is experimental. Its API and its messages can change in the next
   version.

Enable the service with :kconfig:option:`CONFIG_RPC`. It also needs a transport for the
messages.

.. toctree::
   :maxdepth: 1

   rpc/howto-service
   rpc/messages

.. contents::
   :local:
   :depth: 1

What it does
************

Each service of the device offers a *group* of *methods*, for example the group ``heater``
with the methods ``set``, ``off`` and ``state``. A method has parameters and a result, both
with names, types and units.

The device describes all this itself: a client reads the description from the device. Thus a
program can show a form for each method without knowing the device, and a new method needs no
change in this program. The device sends a checksum of the description at the start. If the
checksum is the same as before, a client does not need to read the description again.

The device also sends the version of the application at the start. So a program can save which
firmware it used for a measurement. The version comes from the file :file:`VERSION` of the
application. Set another text with :kconfig:option:`CONFIG_RPC_APP_VERSION`.

The device checks all parameters before a method runs: the type, the limits, and that nothing
is missing or unknown. An error has a code for the program and a text for a person.

What it is for
**************

Use the RPC for actions and questions with one answer. For other tasks, there are better ways:

* Measured values and events that come all the time: use the :ref:`telemetry`. Both work at
  the same time.
* A sequence with exact times: write a :ref:`script <script>`, and start it with a call. A call
  over a network has no exact time.

All methods run in one thread, one after the other. So a method must be short. An action that
takes long, for example a movement, starts in one call. Another call gives its state.

.. _rpc_claims:

Claims
******

During a script, nobody must switch the heater off over the RPC by accident. For this, a
service takes a *claim* with a reason, for example "script assay, run 12". As long as the claim
exists, methods that change something return the error ``busy`` with this reason.

Each method says which access it has:

.. list-table::
   :header-rows: 1

   * - Access
     - Meaning
     - During a claim
   * - ``reads``
     - It changes nothing.
     - works
   * - ``controls``
     - It changes something.
     - ``busy``, except in the group of the claim
   * - ``always``
     - It changes something, and must always work. For example, it stops the script.
     - works

The client gets a message when a claim starts or ends. A claim never starts in the middle of a
method: it waits until the method returned.

A claim blocks only methods of the RPC. Other parts of the firmware, for example the shell, do
not see it.

.. _rpc_sessions:

Sessions and lost connections
*****************************

A device has one client at a time. The client opens a *session*. A second client gets the error
``refused``.

Both sides must know that the other one is still there. Thus the client sends at least one
message in each interval of 1 s. After 5 intervals without a message, the client is lost and
its session ends. Change the numbers with :kconfig:option:`CONFIG_RPC_ALIVE_INTERVAL_MS` and
:kconfig:option:`CONFIG_RPC_ALIVE_MISSED`. Time in which a method runs does not count.

A broken connection does not end the session. The client connects again, and continues the
session. If it did not get the answer of its last call, it sends this call again. The device
does not run the method a second time: it sends the answer that it kept. So each call runs once,
also with a bad connection. Only if the session ended before, nobody knows if the last call ran.
Then the client must read the state.

At the end of a session, the device tells its services about it: once for each session, with
the reason "goodbye" or "lost". A service can then go to a safe state, for example switch its
heater off. If the client comes back in time, the services do not notice anything.

A new session can begin only after all services finished this.

What it does not do
*******************

* There is no login and no encryption. Everybody who can send messages to the device can call
  all methods. The transport must protect the device.
* The device sends no events of the services. For this, use the :ref:`telemetry`.
* A result has no lists. A client reads a list with one call for each entry.

What it costs
*************

On :zephyr:board:`mps2`, the service needs approximately 11 KB of flash and 4.5 KB of RAM with
the default values. This includes the stack of its thread and the buffer for the last answer. A
transport needs a buffer of :kconfig:option:`CONFIG_RPC_MESSAGE_SIZE` bytes for each
connection. Each method needs flash for its description: approximately 80 bytes, 64 bytes for
each parameter, 20 bytes for each field of the result, and the texts.

The service runs approximately 4000 instructions for a call without parameters, and 16000 for
one with eight parameters and eight results. The time for the method itself is not included.

C API
*****

.. doxygengroup:: rpc
   :project: bridle

.. doxygengroup:: rpc_transport
   :project: bridle
