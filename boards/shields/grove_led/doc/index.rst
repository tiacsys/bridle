.. image:: /images/seeed_grove.png
   :align: right

.. _grove_led_shield:

Grove LED Shields
#################

Bridle supports a couple of different LED shields carrying Seeed Studio
`Grove System`_ connectors. Please download and read through the
`Preface - Getting Started`_ and `Introduction to Grove`_ before
use the product. Also have a look on the SiPEED Wiki page about the
`Grove standard interfaces`_.

Seeed Studio LED Shields
************************

Variants and Versions
=====================

Here find the comparison between various variants and versions of Seeed Studio
LED Shields:

+-----------------------+-----------------+----------------------------+------------+--------------------------------+
| Parameter             | LED Button V1.0 | LED Socket Kit V1.3 / V1.0 | LED V1.1   | Variable Color LED V1.1 / V1.0 |
+=======================+=================+============================+============+================================+
| Release Date          | Jun 2018        | Oct 2015 / Feb 2013        | Apr 2011   | Sep 2017 / Apr 2011            |
+-----------------------+-----------------+----------------------------+------------+--------------------------------+
| Operation Voltage     | 3.3V or 5V      | 3.3V or 5V                 | 3.3V or 5V | 5V only                        |
+-----------------------+-----------------+----------------------------+------------+--------------------------------+
| Operation Temperature |                 |                            |            |                                |
+-----------------------+-----------------+----------------------------+------------+--------------------------------+
| Grove Connectors      | 1               | 1                          | 1          | 1                              |
+-----------------------+-----------------+----------------------------+------------+--------------------------------+
| Digital Ports         | 1               | 1                          | 1          | 1                              |
+-----------------------+-----------------+----------------------------+------------+--------------------------------+
| Analog Ports          |                 |                            |            |                                |
+-----------------------+-----------------+----------------------------+------------+--------------------------------+
| UART Ports            |                 |                            |            |                                |
+-----------------------+-----------------+----------------------------+------------+--------------------------------+
| I2C Ports             |                 |                            |            |                                |
+-----------------------+-----------------+----------------------------+------------+--------------------------------+
| SPI Ports             |                 |                            |            |                                |
+-----------------------+-----------------+----------------------------+------------+--------------------------------+

.. toctree::
   :caption: Supported Grove LED Shields
   :maxdepth: 1
   :glob:

   **/index

Utilization
***********

Requirements
============

The shields are used in a :ref:`rig <rigs4zephyr>`. They need a board with a
typed Grove :term:`socket`. :ref:`rigs4zephyr_reference_boards` lists them.

.. list-table::
   :align: center
   :header-rows: 1

   * - Shield
     - LED
     - Sockets
   * - ``grove_led``
     - on or off
     - all Grove sockets
   * - ``grove_pwm_led``
     - dimmable
     - Grove sockets with PWM, on the :ref:`seeeduino_lotus` ``grove_d2`` to
       ``grove_d7``

Both shields use the signal SIG0, which is pin 1 of the connector. They work with
:ref:`grove_led_socket_kit_v1`, :ref:`grove_purple_led_v1` and
:ref:`grove_variable_color_led_v1`. For the :ref:`grove_led_button_v1` use the
shield ``grove_led_button``, which also has the button. The page
:ref:`grove_button_shield` describes it.

Programming
===========

.. rubric:: One LED, without a rig file

Name the shield and the socket when you invoke ``west build``. For example, on
the socket ``grove_d2`` of the :ref:`seeeduino_lotus`:

.. zephyr-app-commands::
   :app: bridle/samples/helloshell
   :build-dir: helloshell-grove_led
   :board: seeeduino_lotus
   :gen-args: -DRIG=grove_led:socket=grove_d2
   :west-args: -p
   :goals: flash
   :compact:

The ``led`` command of the shell switches the LED on and off.

Add ``invert=true`` for a module whose LED lights up when the signal is LOW. This
does not apply to ``grove_pwm_led``.

.. rubric:: Dimmable LEDs, with a rig file

A PWM signal has to be connected to the pin of the socket, in the pin control
settings of the board. The :ref:`seeeduino_lotus` leaves this to the rig. The rig
``lotus_pwm_led`` is an example with two LEDs, on ``grove_d2`` and ``grove_d3``.
Its file ``lotus_pwm_led.overlay`` has the pin control settings:

.. zephyr-app-commands::
   :app: zephyr/samples/drivers/led/pwm
   :build-dir: led_pwm-lotus_pwm_led
   :board: seeeduino_lotus
   :gen-args: -DRIG=lotus_pwm_led
   :west-args: -p
   :goals: flash
   :compact:

References
**********

.. target-notes::
