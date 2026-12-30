.. _rigs4zephyr_reference_boards:

Boards with typed sockets
=========================

These boards in bridle describe their connectors as typed :term:`socket`\ s, so
a :ref:`rig <rigs4zephyr>` can place modules on them by socket name. The link in
the last column leads to the socket names, their pins and their functions.

.. list-table::
   :header-rows: 1

   * - Board
     - Build target
     - Sockets
   * - :ref:`coffeecaller_nrf52_board`
     - ``coffeecaller_nrf52/nrf52840``
     - :ref:`1 Grove <coffeecaller_nrf52_grove_sockets>`
   * - :ref:`cytron_maker_nano_rp2040`
     - ``cytron_maker_nano_rp2040/rp2040``
     - :ref:`2 Grove <cytron_maker_nano_rp2040_grove_sockets>`
   * - :ref:`cytron_maker_pi_rp2040`
     - ``cytron_maker_pi_rp2040/rp2040``
     - :ref:`7 Grove <cytron_maker_pi_rp2040_grove_sockets>`
   * - :ref:`cytron_motion_2350_pro`
     - ``cytron_motion_2350_pro/rp2350a/hazard3_0``
       ``cytron_motion_2350_pro/rp2350a/m33_0``
     - :ref:`3 Grove <cytron_motion_2350_pro_grove_sockets>`
   * - :ref:`mini_usb_rp2040`
     - ``mini_usb_rp2040/rp2040``
     - :ref:`1 Grove <mini_usb_rp2040_grove_sockets>`
   * - :ref:`mini_usb_rp2350`
     - ``mini_usb_rp2350/rp2350a/hazard3_0``
       ``mini_usb_rp2350/rp2350a/m33_0``
     - :ref:`1 Grove <mini_usb_rp2350_grove_sockets>`
   * - :ref:`nucleo_f401re_board-extensions`
     - ``nucleo_f401re/stm32f401xe/bbe``
     - :ref:`1 Arduino <nucleo_f401re_arduino_socket>`
   * - :ref:`picoboy_color_plus`
     - ``picoboy_color_plus/rp2350a/hazard3_0``
       ``picoboy_color_plus/rp2350a/m33_0``
     - :ref:`1 Grove <picoboy_color_plus_grove_sockets>`
   * - :ref:`rpi_pico_board-extensions`
     - ``rpi_pico/rp2040/bbe``
       ``rpi_pico/rp2040/mcuboot/bbe``
       ``rpi_pico/rp2040/w/bbe``
       ``rpi_pico/rp2040/w/mcuboot/bbe``
     - :ref:`1 Pico <rpi_pico_pico_socket>`
   * - :ref:`seeeduino_cm0`
     - ``seeeduino_cm0/samd21g18a``
     - :ref:`3 Grove <seeeduino_cm0_grove_sockets>`
   * - :ref:`seeeduino_lotus`
     - ``seeeduino_lotus/samd21g18a``
     - :ref:`12 Grove <seeeduino_lotus_grove_sockets>`
   * - :ref:`xiao_samd21`
     - ``xiao_samd21/samd21g18a``
     - :ref:`1 XIAO <xiao_samd21_xiao_socket>`

A board with an Arduino, a Pico or a XIAO socket also takes Grove modules, with
a base shield between them. See :ref:`grove_base_shield_rig`.

A board that is not listed here still builds as usual, and classic shields work
on it. It just cannot take a rig.

To find out which boards have the socket that a certain module needs, use
``west rigs --boards-for``. It also covers boards from other modules in the
workspace. See :ref:`rigs4zephyr_reference_commands`.

To add typed sockets to a board of your own, see
:ref:`rigs4zephyr_tutorials_give-a-board-a-socket`.
