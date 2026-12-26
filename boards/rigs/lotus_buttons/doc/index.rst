.. _lotus_buttons_rig:

Lotus Buttons
#############

A :ref:`seeeduino_lotus` with two Grove buttons and one Grove LED: a
:ref:`rig <rigs4zephyr>` with several modules, two of them of the same type.

Assembly
********

.. figure:: lotus_buttons.svg
   :align: center
   :alt: Grove cables connect three Grove sockets of the board with two buttons
         and an LED

   Two button modules and an LED module on the Seeeduino Lotus

You need:

* a :ref:`seeeduino_lotus`
* two :ref:`Grove Buttons <grove_button_v1>` (V1.0 or V1.2) as ``btn_start`` and
  ``btn_stop``
* a Grove LED as ``led_status``, for example the :ref:`grove_led_socket_kit_v1`
* three Grove cables

Plug the modules into these sockets:

.. list-table::
   :header-rows: 1

   * - Module
     - Shield
     - Socket
     - Pin
     - Function
   * - ``btn_start``
     - ``grove_btn``
     - ``grove_d2``
     - PA14 (D2)
     - reports ``INPUT_KEY_0``
   * - ``btn_stop``
     - ``grove_btn``
     - ``grove_d6``
     - PA20 (D6)
     - reports ``INPUT_KEY_1``
   * - ``led_status``
     - ``grove_led``
     - ``grove_a0``
     - PA2 (A0)
     - on or off

Building and Running
********************

.. rubric:: Buttons

This sample logs every input event:

.. zephyr-app-commands::
   :app: zephyr/samples/subsys/input/input_dump
   :build-dir: input_dump-lotus_buttons
   :board: seeeduino_lotus
   :gen-args: -DRIG=lotus_buttons
   :west-args: -p
   :goals: flash
   :compact:

Press and release ``btn_start``, then ``btn_stop``. The console shows the code
11, which is ``INPUT_KEY_0``, and then the code 2, which is ``INPUT_KEY_1``:

.. code-block:: none

   I: input event: dev=rig_gpio_keys    SYN type= 1 code= 11 value=1
   I: input event: dev=rig_gpio_keys    SYN type= 1 code= 11 value=0
   I: input event: dev=rig_gpio_keys    SYN type= 1 code=  2 value=1
   I: input event: dev=rig_gpio_keys    SYN type= 1 code=  2 value=0

.. rubric:: LED

The shell can switch the LED:

.. zephyr-app-commands::
   :app: bridle/samples/helloshell
   :build-dir: helloshell-lotus_buttons
   :board: seeeduino_lotus
   :gen-args: -DRIG=lotus_buttons
   :west-args: -p
   :goals: flash
   :compact:

The LED belongs to the same device as the three LEDs of the board, which have the
numbers 0 to 2. It has the number 3:

.. code-block:: console

   uart:~$ led on leds 3
   uart:~$ led off leds 3

How It Works
************

:bridle_file:`lotus_buttons.yml <boards/rigs/lotus_buttons/lotus_buttons.yml>`
has one entry for each module:

.. literalinclude:: ../lotus_buttons.yml
   :language: yaml
   :start-at: instances:

* Both buttons use the shield ``grove_btn``. Their names keep them apart, and
  each has its own socket and key code.
* The sockets have the names that the board gives them. That is why this rig fits
  only the Seeeduino Lotus. The page :ref:`grove_starter_rig` shows a rig that
  fits several boards, and explains the other files of a rig.

:bridle_file:`lotus_buttons_defconfig <boards/rigs/lotus_buttons/lotus_buttons_defconfig>`
enables the drivers for the buttons and the LED:

.. literalinclude:: ../lotus_buttons_defconfig
   :language: cfg
   :start-at: CONFIG_INPUT

See also :ref:`grove_button_shield` and :ref:`grove_led_shield`.
