.. _grove_starter_rig:

Grove Starter
#############

A board with a Grove button that has an LED: a small :ref:`rig <rigs4zephyr>` to
try out, and to copy when you write your own.

Assembly
********

.. figure:: grove_starter.svg
   :align: center
   :alt: A Grove cable connects a Grove socket of the board with the module

   One LED Button module on a Grove socket of the board

You need:

* one of the boards below
* a :ref:`Grove LED Button <grove_button_led_v1>`
* a Grove cable

Compatible Boards
*****************

The rig works on all boards with a Grove socket. Plug the module into this one:

.. list-table::
   :header-rows: 1

   * - Board
     - Socket
     - Pin of the LED
     - Pin of the button
   * - :ref:`coffeecaller_nrf52_board`
     - ``grove_d17``
     - P0.24
     - P0.20
   * - :ref:`cytron_maker_nano_rp2040`
     - ``grove_d15``
     - GP27
     - GP26
   * - :ref:`cytron_maker_pi_rp2040`
     - ``grove_d3``
     - GP3
     - GP2
   * - :ref:`cytron_motion_2350_pro`
     - ``grove_d27``
     - GP27
     - GP26
   * - :ref:`mini_usb_rp2040`
     - ``grove_d17``
     - GP17
     - GP16
   * - :ref:`mini_usb_rp2350`
     - ``grove_d17``
     - GP17
     - GP16
   * - :ref:`picoboy_color_plus`
     - ``grove_i2c_socket``
     - GP21
     - GP20
   * - :ref:`seeeduino_cm0`
     - ``grove_uart_socket``
     - PB23
     - PB22
   * - :ref:`seeeduino_lotus`
     - ``grove_d3``
     - PA9 (D3)
     - PA8 (D4)

The CoffeeCaller has a Qwiic connector, so it needs an adapter cable.

To use another socket of your board, name it in the command below, for example
``-DRIG=grove_starter:button_socket=grove_d5``.

Building and Running
********************

This sample switches the LED on while you press the button:

.. zephyr-app-commands::
   :app: zephyr/samples/basic/button
   :build-dir: button-grove_starter
   :board: seeeduino_lotus
   :gen-args: -DRIG=grove_starter
   :west-args: -p
   :goals: flash
   :compact:

Press and release the button. The console also shows it, with the code 11, which
is ``INPUT_KEY_0``:

.. code-block:: none

   Press the button
   Button 11 pressed at 98894
   Button 11 released at 106373

The rig provides the devicetree aliases ``led0`` and ``sw0``, so it also works with
other samples that need them, for example :zephyr:code-sample:`blinky`. They then
use the module, also on boards with an LED and a button of their own.

How It Works
************

A rig is a folder in :file:`boards/rigs` with these files.

:bridle_file:`rig.yml <boards/rigs/grove_starter/rig.yml>` gives the rig its
name:

.. literalinclude:: ../rig.yml
   :language: yaml
   :start-at: rig:

:bridle_file:`grove_starter.yml <boards/rigs/grove_starter/grove_starter.yml>`
lists the sockets that the rig needs, and the modules that are plugged into
them:

.. literalinclude:: ../grove_starter.yml
   :language: yaml
   :start-at: sockets:

``button_socket`` is a name of the rig, not of a board. If a board has only one
Grove socket, it is clear which one is meant. For a board with several, a file
in the folder :file:`boards` says so, for example
:bridle_file:`boards/seeeduino_lotus.yml <boards/rigs/grove_starter/boards/seeeduino_lotus.yml>`:

.. literalinclude:: ../boards/seeeduino_lotus.yml
   :language: yaml
   :start-at: sockets:

:bridle_file:`grove_starter_defconfig <boards/rigs/grove_starter/grove_starter_defconfig>`
enables the drivers that the modules need:

.. literalinclude:: ../grove_starter_defconfig
   :language: cfg
   :start-at: CONFIG_INPUT

:bridle_file:`grove_starter.overlay <boards/rigs/grove_starter/grove_starter.overlay>`
is optional. It has devicetree that the rig file cannot describe, here the
aliases:

.. literalinclude:: ../grove_starter.overlay
   :language: devicetree
   :start-at: / {

Making It Your Own
******************

Copy the folder, and use the new name for the folder, its files and in
:file:`rig.yml`. Then change the rig file:

* **Another board:** if it has several Grove sockets, add a file for it. The
  names are in :ref:`rigs4zephyr_reference_boards`.
* **Another key:** use one of the ``INPUT_KEY_*`` or ``INPUT_BTN_*`` names from
  :zephyr_file:`include/zephyr/dt-bindings/input/input-event-codes.h`.
* **More modules:** add a socket and an entry for each. See
  :ref:`grove_button_shield` for an example with two buttons.

This command lists the boards that a rig fits:

.. code-block:: console

   $ west rigs --boards-for grove_starter

:ref:`rigs4zephyr_reference_rig-file` describes everything a rig file can
contain.
