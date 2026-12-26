.. _lotus_pwm_led_rig:

Lotus PWM LED
#############

A :ref:`seeeduino_lotus` with two dimmable Grove LEDs: a
:ref:`rig <rigs4zephyr>` that also has pin control settings for the board.

Assembly
********

.. figure:: lotus_pwm_led.svg
   :align: center
   :alt: Grove cables connect two Grove sockets of the board with two LEDs

   Two LED modules on the Seeeduino Lotus

You need:

* a :ref:`seeeduino_lotus`
* two Grove LEDs that the shield ``grove_pwm_led`` supports, for example the
  :ref:`grove_led_socket_kit_v1`, see :ref:`grove_led_shield`
* two Grove cables

Plug the modules into these sockets:

.. list-table::
   :header-rows: 1

   * - Module
     - Shield
     - Socket
     - Pin
     - PWM
   * - ``led_1``
     - ``grove_pwm_led``
     - ``grove_d2``
     - PA14 (D2)
     - TCC0, channel 0
   * - ``led_2``
     - ``grove_pwm_led``
     - ``grove_d3``
     - PA9 (D3)
     - TCC0, channel 1

Building and Running
********************

This sample tests one LED after the other:

.. zephyr-app-commands::
   :app: zephyr/samples/drivers/led/pwm
   :build-dir: led_pwm-lotus_pwm_led
   :board: seeeduino_lotus
   :gen-args: -DRIG=lotus_pwm_led
   :west-args: -p
   :goals: flash
   :compact:

It switches each LED on and off, makes it brighter and darker, and lets it blink.
The LED 0 is on the board itself. The LEDs of the rig follow with their names:

.. code-block:: none

   Testing LED 1 - led_1_gpwm_led
     Turned on
     Turned off
     Increasing brightness gradually
     Decreasing brightness gradually

How It Works
************

:bridle_file:`lotus_pwm_led.yml <boards/rigs/lotus_pwm_led/lotus_pwm_led.yml>`
has one entry for each LED:

.. literalinclude:: ../lotus_pwm_led.yml
   :language: yaml
   :start-at: instances:

Pin Control
===========

A PWM signal reaches a pin only if the pin control settings connect the two. The
Seeeduino Lotus leaves these settings empty for TCC0, because they depend on the
sockets in use. So the rig has a file of its own for them,
:bridle_file:`lotus_pwm_led.overlay <boards/rigs/lotus_pwm_led/lotus_pwm_led.overlay>`:

.. literalinclude:: ../lotus_pwm_led.overlay
   :language: devicetree
   :start-at: #include

The build adds the overlay by itself, because it has the name of the rig.

Using Other Sockets
===================

If you move an LED to another socket, change two files: the socket in
:file:`lotus_pwm_led.yml`, and the pin in :file:`lotus_pwm_led.overlay`.

Each LED needs a PWM channel of its own. Two sockets can share a channel: the
sockets ``grove_d2`` and ``grove_d4`` both use channel 0 of TCC0, so they cannot
be used together.

Drivers
=======

:bridle_file:`lotus_pwm_led_defconfig <boards/rigs/lotus_pwm_led/lotus_pwm_led_defconfig>`
enables the drivers for PWM and LEDs:

.. literalinclude:: ../lotus_pwm_led_defconfig
   :language: cfg
   :start-at: CONFIG_PWM

The page :ref:`grove_starter_rig` explains the other files of a rig.
