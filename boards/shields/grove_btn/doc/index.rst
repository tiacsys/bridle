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

The ``grove_btn`` shield is used in a :ref:`rig <rigs4zephyr>`. It needs a board
with a typed Grove :term:`socket`. :ref:`rigs4zephyr_reference_boards` lists
them. The button uses the signal SIG0, which is pin 1 of the connector, so it
works on every Grove socket.

.. list-table::
   :align: center
   :header-rows: 1

   * - Module
     - Use in a rig
   * - :ref:`grove_button_v1`
     - ``grove_btn``
   * - :ref:`grove_dual_button_v1`
     - ``grove_btn`` with ``invert``, only the button on pin 1
   * - :ref:`grove_button_led_v1`
     - not supported yet, the button is on pin 2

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

Add ``invert=true`` for a module whose signal is LOW when the button is pressed:

.. zephyr-app-commands::
   :app: zephyr/samples/subsys/input/input_dump
   :build-dir: input_dump-grove_btn
   :board: seeeduino_lotus
   :gen-args: -DRIG=grove_btn:socket=grove_d2:invert=true:gb_key.zephyr,code=INPUT_KEY_0
   :west-args: -p
   :goals: flash
   :compact:

.. rubric:: One button, with a rig file

A rig file keeps the same settings in the repository. Bridle has a small rig to
learn from, :bridle_file:`boards/rigs/grove_starter/grove_starter.yml`:

.. literalinclude:: ../../../rigs/grove_starter/grove_starter.yml
   :language: yaml
   :start-at: instances:

It works on every board with a socket ``grove_d3``, for example on the
:ref:`cytron_maker_pi_rp2040`:

.. zephyr-app-commands::
   :app: zephyr/samples/subsys/input/input_dump
   :build-dir: input_dump-grove_starter
   :board: cytron_maker_pi_rp2040
   :gen-args: -DRIG=grove_starter
   :west-args: -p
   :goals: flash
   :compact:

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
