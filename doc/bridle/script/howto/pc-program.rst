.. _script_howto_pc_program:

Run a script from a program on the PC
=====================================

A program on a PC can send a script, start it, follow it to its end and read its result. It calls
the methods of the group ``script`` of the RPC service, see :ref:`script_reference_rpc`.

Prepare the firmware
********************

#. Enable the RPC service with :kconfig:option:`CONFIG_RPC` and a transport. The option
   :kconfig:option:`CONFIG_SCRIPT_RPC` is then on.

#. To send scripts, enable :kconfig:option:`CONFIG_SCRIPT_FS`, and mount its file system.

Run a script
************

#. Send the script. Call ``begin`` with the name, the size in bytes and the CRC-32
   (IEEE 802.3) of the file.

#. Call ``write`` with the offset and the next bytes, until all bytes are sent. A part
   must fit into a message. The first message of the device gives the size of a message. A call
   of ``write`` needs up to 41 bytes besides the data.

#. Call ``finish``. The device compares the size and the CRC-32. Only then the file
   becomes the script. After an error, the old script stays.

#. Call ``start`` with the name and the values of the parameters, see
   :ref:`script_howto_params`. Keep the two numbers of the result: ``run`` and ``boot``.

#. Call ``result`` with ``run``, until ``result`` has a value. If ``boot`` differs from the
   number of ``start``, the device restarted. This result belongs to another run then.

#. To end the script earlier, call ``stop`` or ``abort`` with ``run``.

To know whether the device already has a script, call ``list``, and compare ``version`` with the
CRC-32 of the file.

If the answer to start is lost
******************************

In the same session, send the same call with the same id again. The device does not start the
script a second time, but sends the answer that it kept, see :ref:`rpc_sessions`.

In a new session, do not call ``start`` at once: the script can run already, or have ended. Call
``status``.
It gives ``run``, ``boot``, and ``name`` while a script runs. Then call ``result`` with ``run``:
``name`` and ``version`` tell which script it was. A program that called ``status`` before
``start`` also knows the number of the run before: without a higher number, nothing started.

The numbers ``run`` and ``boot`` identify one run. The telemetry shows the same numbers. The
number of the run in :ref:`the run log <script_howto_log>` is a different one.

Try it with the sample
**********************

The RPC sample has a small client. With the file :file:`script.conf`, it also runs scripts. The
client needs the Python package ``cbor2``.

#. Build the sample and start it:

   .. zephyr-app-commands::
      :app: bridle/samples/rpc
      :build-dir: rpc-script
      :board: native_sim/native/64
      :gen-args: -DEXTRA_CONF_FILE=script.conf -DEXTRA_DTC_OVERLAY_FILE=script.overlay -DCONFIG_SCRIPT_LUA_HEAP_SIZE=65536
      :west-args: -p
      :goals: run
      :host-os: unix

#. Start the client in another terminal:

   .. code-block:: console

      python3 bridle/samples/rpc/client.py

#. Type or paste these lines. The line ``upload`` sends a file with ``begin``, ``write`` and
   ``finish``. The line ``wait`` calls ``result`` until the run ends:

   .. code-block:: console

      upload bridle/samples/rpc/scripts/count.lua
      script.start name=count values={"count":2}
      wait 1

   The client answers, on a device that just started. The ``Event`` line shows that the other
   services are blocked:

   .. code-block:: console

      Done
      run = 1 , boot = 201550456264017
      Event: ['rpc', 'claim', {'reason': 'script count, run 1', 'free': 'script'}]
      name = count, result = done, error = None

Errors of the values
********************

``start`` checks only the form of the values: their number and the length of the names and
texts. The declaration is in the script. Thus, an unknown name, a wrong type or a value outside
of its limits ends the run before ``setup()``. ``result`` then gives ``refused``, and ``error``
has the name of the parameter. A wrong declaration in the script gives ``failed``.

While a script runs
*******************

Only one script runs at a time, also a script from the shell or the prompt. During this time:

* ``start`` returns the error ``busy`` with the name and the number of the run.
* ``begin``, ``write``, ``finish`` and ``delete`` return ``busy``.
* The controlling methods of all other services return ``busy``. Their reading methods work.
* ``stop`` and ``abort`` work.

After ``busy``, an upload continues at the same offset.

If the client is lost
*********************

If the RPC service loses the client, or if the client says goodbye, the engine stops the script
that this client started, and the function ``teardown()`` runs. A script from the shell
continues. An incomplete upload is removed.

If ``main()`` does not end within
:kconfig:option:`CONFIG_SCRIPT_RPC_ABORT_TIMEOUT_MS`, the engine aborts the script. Then
``teardown()`` does not run, and the application must switch its outputs off itself. A
``teardown()`` that runs is not aborted: it has a limit of its own,
:kconfig:option:`CONFIG_SCRIPT_TEARDOWN_TIMEOUT_MS`.

A client that comes back in time continues its session, and the script continues too. A new
client can come before the old script has ended. It then gets ``busy``, and can call
``status`` and ``abort``.

.. note::

   This is not a safe state of the device. An output that another service switched on directly
   stays on, if that service does nothing at the end of a session.

Time of the file methods
************************

A method runs in the thread of the RPC service. The time in a method does not count for the
heartbeat. With a simulated flash that needs 85 ms to erase a block of 4 KB, ``write``
needs about 90 ms, and sometimes 180 ms. A file of 8 KB needs about 1 s.

``list`` reads the whole file to compute ``version``. On |zephyr:board:mps2| in QEMU, this takes
12 ms to 18 ms for a file of 8 KB, ``start`` takes 5 ms, ``delete`` 3 ms, and the other methods
less than 1 ms. A running script waits during a method. Thus, do not call ``list`` while a script
runs.
