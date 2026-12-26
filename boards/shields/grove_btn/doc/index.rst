.. image:: /images/seeed_grove.png
   :align: right

.. _grove_button_shield:

Grove Button Shields
####################

Bridle supports several Button modules by Seeed Studio with a `Grove System`_
connector. Please read through the `Preface - Getting Started`_ and the
`Introduction to Grove`_ before you use them. Also have a look at the SiPEED
Wiki page about the `Grove standard interfaces`_.

Seeed Studio Button Shields
***************************

Variants and Versions
=====================

This table compares the variants and versions of the Seeed Studio Button
Shields:

+-----------------------+------------------+-----------------+--------------+--------------+
| Parameter             | Dual Button V1.0 | LED Button V1.0 | Button V1.2  | Button V1.0  |
+=======================+==================+=================+==============+==============+
| Release Date          | Sep 2019         | Jun 2018        | Dec 2016     | Apr 2011     |
+-----------------------+------------------+-----------------+--------------+--------------+
| Operation Voltage     | 3.3V or 5V       | 3.3V or 5V      | 3.3V or 5V   | 3.3V or 5V   |
+-----------------------+------------------+-----------------+--------------+--------------+
| Operation Temperature |                  |                 | -25℃ to +70℃ | -25℃ to +70℃ |
+-----------------------+------------------+-----------------+--------------+--------------+
| Grove Connectors      | 1                | 1               | 1            | 1            |
+-----------------------+------------------+-----------------+--------------+--------------+
| Digital Ports         | 1                | 1               | 1            | 1            |
+-----------------------+------------------+-----------------+--------------+--------------+
| Analog Ports          |                  |                 |              |              |
+-----------------------+------------------+-----------------+--------------+--------------+
| UART Ports            |                  |                 |              |              |
+-----------------------+------------------+-----------------+--------------+--------------+
| I2C Ports             |                  |                 |              |              |
+-----------------------+------------------+-----------------+--------------+--------------+
| SPI Ports             |                  |                 |              |              |
+-----------------------+------------------+-----------------+--------------+--------------+

.. toctree::
   :caption: Supported Grove Button Shields
   :maxdepth: 1
   :glob:

   **/index

Utilization
***********

Requirements
============

The shields are used in a :ref:`rig <rigs4zephyr>`. They need a board with a
typed Grove :term:`socket`. :ref:`rigs4zephyr_reference_boards` lists them. SIG0
is pin 1 of the connector, and SIG1 is pin 2.

.. list-table::
   :align: center
   :header-rows: 1

   * - Module
     - Shield
     - SIG0
     - SIG1
     - Key codes to assign
   * - :ref:`grove_button_v1`
     - ``grove_btn``
     - button
     - –
     - ``gb_key``
   * - :ref:`grove_dual_button_v1`
     - ``grove_dual_button``
     - first button
     - second button
     - ``gdb_key1``, ``gdb_key2``
   * - :ref:`grove_button_led_v1`
     - ``grove_led_button``
     - LED
     - button
     - ``glb_key``

Programming
===========

.. rubric:: One button, without a rig file

Name the shield, the socket and the key code when you invoke ``west build``. The
key code has no default, because every button needs its own. It is one of the
``INPUT_KEY_*`` or ``INPUT_BTN_*`` names from
:zephyr_file:`include/zephyr/dt-bindings/input/input-event-codes.h`.

For example, on the socket ``grove_d2`` of the :ref:`seeeduino_lotus`:

.. zephyr-app-commands::
   :app: zephyr/samples/subsys/input/input_dump
   :build-dir: input_dump-grove_btn
   :board: seeeduino_lotus
   :gen-args: -DRIG=grove_btn:socket=grove_d2:gb_key.zephyr,code=INPUT_KEY_0
   :west-args: -p
   :goals: flash
   :compact:

Add ``invert=true`` for another module with one button, if its signal is LOW when
the button is pressed:

.. zephyr-app-commands::
   :app: zephyr/samples/subsys/input/input_dump
   :build-dir: input_dump-grove_btn
   :board: seeeduino_lotus
   :gen-args: -DRIG=grove_btn:socket=grove_d2:invert=true:gb_key.zephyr,code=INPUT_KEY_0
   :west-args: -p
   :goals: flash
   :compact:

.. rubric:: Dual Button and LED Button

These shields know that their buttons are active low, so they need no
``invert``. Each button of the Dual Button needs a key code:

.. zephyr-app-commands::
   :app: zephyr/samples/subsys/input/input_dump
   :build-dir: input_dump-grove_dual_button
   :board: seeeduino_lotus
   :gen-args: -DRIG=grove_dual_button:socket=grove_d2:gdb_key1.zephyr,code=INPUT_KEY_0:gdb_key2.zephyr,code=INPUT_KEY_1
   :west-args: -p
   :goals: flash
   :compact:

The LED Button adds a button and an LED:

.. zephyr-app-commands::
   :app: zephyr/samples/subsys/input/input_dump
   :build-dir: input_dump-grove_led_button
   :board: seeeduino_lotus
   :gen-args: -DRIG=grove_led_button:socket=grove_d2:glb_key.zephyr,code=INPUT_KEY_0
   :west-args: -p
   :goals: flash
   :compact:

.. rubric:: One button, with a rig file

A rig file keeps the same settings in the repository. The rig
:ref:`grove_starter_rig` has one button, and its page explains the files.

.. rubric:: Several buttons

Each button is one more entry in the list of instances, with its own name, socket
and key code. ``invert: true`` flips the signal, as on the command line:

.. code-block:: yaml

   instances:
     - name: btn_start
       shield: grove_btn
       socket: grove_d2
       params:
         gb_key:
           zephyr,code: INPUT_KEY_0
     - name: btn_stop
       shield: grove_btn
       socket: grove_d6
       invert: true
       params:
         gb_key:
           zephyr,code: INPUT_KEY_1

These are the buttons of the rig ``lotus_buttons``, which also has an LED:

.. zephyr-app-commands::
   :app: zephyr/samples/subsys/input/input_dump
   :build-dir: input_dump-lotus_buttons
   :board: seeeduino_lotus
   :gen-args: -DRIG=lotus_buttons
   :west-args: -p
   :goals: flash
   :compact:

References
**********

.. target-notes::
