.. _rpc-sample:

RPC
###

Control a small device from a PC with the :ref:`rpc`.

Overview
********

The sample is a device with a fan, without any hardware. A client on the PC can start the
fan, change its speed, stop it and read its state. If the client says goodbye or is lost,
the fan stops.

* :file:`src/fan.c` is the fan. It does not know the RPC.
* :file:`src/fan_rpc.c` offers the functions of the fan to a client. The guide
  :ref:`rpc_howto_service` explains such a file.
* :file:`client.py` is a small client in Python. It follows only the schema of the
  messages, see :ref:`rpc_messages`.

The client is small, and it stops if the connection breaks. If you use it as a start for your own
client, add these parts:

* After a broken connection, connect again and continue the session with ``resume``.
* If no answer comes in time, send the same call with the same id again.
* After the error ``refused``, tell the user and try again each second.
* Do not send a message that is longer than ``size`` in the first answer of the device.
* Use the events that come during a call. This client drops them.

Requirements
************

The client needs Python on Linux and the package ``cbor2``:

.. code-block:: console

   $ python3 -m pip install cbor2

With the network stack of Zephyr, the sample needs approximately 92 KB of flash and 45 KB
of RAM on |zephyr:board:mps2|.

The automatic tests use the following platforms (located
in :bridle_file:`samples/rpc/tests.yaml`):

.. table-from-tests-yaml::

Building and Running
********************

* As |zephyr:board:native_sim|:

  .. zephyr-app-commands::
     :app: bridle/samples/rpc
     :build-dir: rpc-native_sim
     :board: native_sim
     :west-args: -p
     :goals: run
     :host-os: unix

  Start the client in a second terminal:

  .. code-block:: console

     $ python3 bridle/samples/rpc/client.py

  Write a call in each line. Press :kbd:`CTRL+D` or :kbd:`CTRL+C` to say goodbye.

* As |zephyr:board:native_sim|, together with the :ref:`telemetry_live_view`: add
  ``-DEXTRA_CONF_FILE=telemetry.conf`` to the build. A browser and the client can then use
  the device at the same time.

* On a board with a network: give the board an IP address, and offer the RPC at this
  address. This example builds the sample for |zephyr:board:mps2|:

  .. zephyr-app-commands::
     :app: bridle/samples/rpc
     :build-dir: rpc-network
     :board: mps2/an385
     :west-args: -p
     :gen-args: -DCONFIG_NET_CONFIG_SETTINGS=y -DCONFIG_NET_CONFIG_MY_IPV4_ADDR=\"192.0.2.1\" -DCONFIG_RPC_TCP_HOST=\"192.0.2.1\"
     :goals: build
     :host-os: unix

  The client then needs the option ``--host 192.0.2.1``.

  .. note::

     In QEMU, the network of this board stops after it gets a TCP segment with 1459 or 1460
     bytes, the two largest sizes. Only a new start of QEMU helps. The echo sample of Zephyr has
     the same problem. The messages of this sample are shorter.

  .. warning::

     There is no login. Everybody in this network can control the device, see
     :ref:`rpc_tcp`.

* With scripts: the client sends a script to the device and runs it, see
  :ref:`script_howto_pc_program`. The file :file:`script.conf` adds the script engine and a file
  system in a simulated flash:

  .. zephyr-app-commands::
     :app: bridle/samples/rpc
     :build-dir: rpc-script
     :board: native_sim/native/64
     :gen-args: -DEXTRA_CONF_FILE=script.conf -DEXTRA_DTC_OVERLAY_FILE=script.overlay -DCONFIG_SCRIPT_LUA_HEAP_SIZE=65536
     :west-args: -p
     :goals: run
     :host-os: unix

  In the client, the line ``upload`` with the name of a file sends this file as a script:

  .. code-block:: console

     upload bridle/samples/rpc/scripts/count.lua
     script.start name=count values={"count":2}
     wait 1

Sample Output
=============

The client first shows the methods of the device. The lines ``fan.set speed=40``,
``fan.state`` and ``fan.set speed=10`` are the input:

.. code-block:: console

   rpc sample 1.0.0, start 12773d41dcdc, session 1
   fan.set: Start the fan or change its speed
       speed: Speed of the fan, 20 to 100 %
   fan.state: Read the speed
   fan.stop: Stop the fan
   fan.set speed=40
   Done
   fan.state
   speed = 40 %
   fan.set speed=10
   Error: The value is outside of the limits

The log of the device:

.. code-block:: console

   [00:00:00.000,000] <inf> rpc: Port 8081 at "127.0.0.1"
   [00:00:01.030,003] <inf> rpc: Client samples/rpc, session 1
   [00:00:02.010,001] <inf> fan: 40 %
   [00:00:05.010,001] <inf> rpc: The client said goodbye
   [00:00:05.010,001] <inf> fan: Off
