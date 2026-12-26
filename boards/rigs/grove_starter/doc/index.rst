.. _grove_starter_rig:

Grove Starter
#############

A board with one Grove button: a small :ref:`rig <rigs4zephyr>` to try out, and
to copy when you write your own.

Assembly
********

.. figure:: grove_starter.svg
   :align: center
   :alt: A Grove cable connects a Grove socket of the board with the module

   One button module on a Grove socket of the board

You need:

* one of the boards below
* a :ref:`Grove Button <grove_button_v1>` (V1.0 or V1.2), or another module
  that the shield ``grove_btn`` supports, see :ref:`grove_button_shield`
* a Grove cable

Compatible Boards
*****************

The rig works on all boards with a Grove socket. Plug the module into this one:

.. list-table::
   :header-rows: 1

   * - Board
     - Socket
     - Pin of the button
   * - :ref:`coffeecaller_nrf52_board`
     - ``grove_d17``
     - P0.24
   * - :ref:`cytron_maker_nano_rp2040`
     - ``grove_d15``
     - GP27
   * - :ref:`cytron_maker_pi_rp2040`
     - ``grove_d3``
     - GP3
   * - :ref:`cytron_motion_2350_pro`
     - ``grove_d27``
     - GP27
   * - :ref:`mini_usb_rp2040`
     - ``grove_d17``
     - GP17
   * - :ref:`mini_usb_rp2350`
     - ``grove_d17``
     - GP17
   * - :ref:`picoboy_color_plus`
     - ``grove_i2c_socket``
     - GP21
   * - :ref:`seeeduino_cm0`
     - ``grove_uart_socket``
     - PB23
   * - :ref:`seeeduino_lotus`
     - ``grove_d3``
     - PA9 (D3)

The CoffeeCaller has a Qwiic connector, so it needs an adapter cable.

To use another socket of your board, name it in the command below, for example
``-DRIG=grove_starter:button_socket=grove_d5``.

Building and Running
********************

This sample logs every input event:

.. zephyr-app-commands::
   :app: zephyr/samples/subsys/input/input_dump
   :build-dir: input_dump-grove_starter
   :board: seeeduino_lotus
   :gen-args: -DRIG=grove_starter
   :west-args: -p
   :goals: flash
   :compact:

Press and release the button. The console shows two events with the code 11,
which is ``INPUT_KEY_0``. The value is 1 for pressed and 0 for released:

.. code-block:: none

   I: input event: dev=rig_gpio_keys    SYN type= 1 code= 11 value=1
   I: input event: dev=rig_gpio_keys    SYN type= 1 code= 11 value=0

On a board with buttons of its own, ``dev`` is the name of their devicetree
node, because one driver serves them all.

If the two values are swapped, your module has an inverted signal. Add
``invert: true`` below ``socket:`` in the rig file.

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
