.. _telemetry-sample:

Telemetry
#########

Publish made-up signals with the :ref:`telemetry`.

Overview
********

The sample is a small device without any hardware. It heats a block, and then a pump
moves until a detector finds fluid. This repeats until you stop it. The sample publishes:

* three temperatures, 10 times in a second, from a thread
* the position of the pump, 50 times in a second, from an interrupt
* four channels of an ADC, 100 times in a second, from an interrupt
* the states of the heater and of the pump
* events, for example when the detector finds fluid

:file:`src/signals.c` makes the signals. :file:`src/console.c` reads the messages and
writes them to the console. Each message is one line with hexadecimal digits. The script
:file:`show.py` makes them readable on the PC, and can save them as a recording.

Requirements
************

The sample needs approximately 24 KB of flash and 25 KB of RAM on
|zephyr:board:mps2|. It uses no peripherals except the console. The script needs the
Python package ``cbor2``:

.. code-block:: console

   $ python3 -m pip install cbor2

The automatic tests use the following platforms (located
in :bridle_file:`samples/telemetry/tests.yaml`):

.. table-from-tests-yaml::

Building and Running
********************

* As |zephyr:board:native_sim|:

  .. zephyr-app-commands::
     :app: bridle/samples/telemetry
     :build-dir: telemetry-native_sim
     :board: native_sim
     :west-args: -p
     :goals: build
     :host-os: unix

  Start the program, and give its output to the script:

  .. code-block:: console

     $ build/telemetry-native_sim/zephyr/zephyr.exe | \
           python3 bridle/samples/telemetry/show.py --output recording.cbor

  .. hint:: Press :kbd:`CTRL+C` to stop the program.

* As |zephyr:board:native_sim|, with the :ref:`telemetry_live_view`:

  .. zephyr-app-commands::
     :app: bridle/samples/telemetry
     :build-dir: telemetry-websocket
     :board: native_sim
     :west-args: -p
     :gen-args: -DEXTRA_CONF_FILE=websocket.conf
     :goals: run
     :host-os: unix

  Open http://localhost:8080 in a browser. The console shows no messages in this
  configuration, because there is one reader at a time.

* As emulation of |zephyr:board:mps2|:

  .. zephyr-app-commands::
     :app: bridle/samples/telemetry
     :build-dir: telemetry-mps2
     :board: mps2/an385
     :west-args: -p
     :goals: run
     :host-os: unix

  .. hint:: Exit QEMU by pressing :kbd:`CTRL+A` :kbd:`x`.

* With a script: add ``-DEXTRA_CONF_FILE=script.conf`` to the build. The script
  :file:`steps.lua` then runs every 5 seconds, and its events are on the same timebase, see
  :ref:`script_howto_telemetry`. The sample then needs approximately 143 KB of flash and
  69 KB of RAM on |zephyr:board:mps2|.

* With a script and the live view: add ``-DEXTRA_CONF_FILE="websocket.conf;script.conf"``
  to the build for |zephyr:board:native_sim|. In the browser, you can then
  :ref:`compare two runs of the script <telemetry_compare>`.

* With the CPU load and the memory: add
  ``-DEXTRA_CONF_FILE="websocket.conf;script.conf;metrics.conf"`` to the build for
  |zephyr:board:native_sim|. The browser then also shows the groups ``kernel`` and
  ``script``, see :ref:`telemetry_metrics`. The memory of the script rises in three steps,
  and falls again. On |zephyr:board:native_sim|, C code takes no simulated time, thus the
  CPU load of this sample stays near 0 %. A long calculation in a script does count. For real
  values, use ``-DEXTRA_CONF_FILE="script.conf;metrics.conf"`` for |zephyr:board:mps2| or
  hardware. The sample then needs approximately 146 KB of flash and 70 KB of RAM on
  |zephyr:board:mps2|.

Sample Output
=============

The script shows the last sample of each block:

.. code-block:: console

        0.000 s  hello from telemetry sample: adc, pump, temperature
        0.000 s  heater state: heating
        0.000 s  pump state: idle
        0.161 s  adc, 16 samples: detector 0.52 V, signal 0.32 V, pressure 0.00 bar, supply 12.01 V
        0.221 s  pump, 11 samples: position 0.00 steps
        0.301 s  temperature, 3 samples: block 28.28 °C, chamber 23.19 °C, ambient 22.00 °C
        ...
        7.301 s  heater state: holding
        7.301 s  pump state: moving
        7.361 s  adc, 16 samples: detector 0.49 V, signal 0.32 V, pressure 0.35 bar, supply 11.99 V
        7.481 s  pump, 11 samples: position 36.00 steps
        7.501 s  temperature, 3 samples: block 65.06 °C, chamber 64.23 °C, ambient 22.00 °C
        ...
       11.301 s  measure fluid: True
       11.301 s  pump state: idle
       11.301 s  heater state: off
       11.361 s  adc, 16 samples: detector 2.33 V, signal 1.20 V, pressure -0.00 bar, supply 12.01 V

The events of the script, without the lines of the other sources:

.. code-block:: console

        5.001 s  script end: None
        5.001 s  script run: 2
        5.001 s  script start: steps
        5.001 s  script print: step 1
        6.003 s  script print: step 2
        7.005 s  script print: step 3
        9.009 s  script start: None
        9.009 s  script end: done
