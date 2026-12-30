.. image:: /images/seeed_grove.png
   :align: right

.. _grove_shield_legacy:

Grove Base Shields (deprecated)
###############################

.. admonition:: Deprecated
   :class: warning

   The shields ``seeed_grove_base_v1``, ``seeed_grove_base_v2``,
   ``seeed_grove_xiao_v1`` and ``seeed_grove_rpipico_v1`` will be removed in a
   future release. On a board with a typed Arduino, Pico or XIAO socket, use the
   new base shields in a rig instead. The page :ref:`grove_shield` describes them,
   and also the hardware.

Utilization
***********

Laced Grove Signal Interface
============================

All Grove Interconnect Shields provide their specific interface for general
signal mapping, the |Laced Grove Signal Interface|.

Following mappings are well known:

   * ``grove_gpios``: GPIO mapping
   * ``grove_pwms``: PWM mapping

GPIO mapping
------------

.. tabs::

   .. group-tab:: Arduino Uno Header

      This is the **GPIO signal line mapping** from an `Arduino Uno R3`_
      or `Arduino Uno R2`_ header bindet with :dtcompatible:`arduino-header-r3`.

      .. include:: grove_attention-mimxrt1010_evk.rsti

      .. include:: grove_gpios_arduino_header.rsti

   .. group-tab:: Seeeduino XIAO Header

      This is the **GPIO signal line mapping** from a `Seeeduino XIAO`_
      header bindet with :dtcompatible:`seeed,xiao-gpio`.

      .. include:: grove_gpios_seeedxiao_header.rsti

   .. group-tab:: Raspberry Pi Pico Header

      This is the **GPIO signal line mapping** from a `Raspberry Pi Pico R3`_
      or `Raspberry Pi Pico R3 W`_ header bindet with
      :dtcompatible:`raspberrypi,pico-header-r3`.

      In combination with some very few boards, such as the |RP2040-ETH|
      from Waveshare, not all signals are connected due to the reduced
      number of pins. The shield cannot account for this limitation. All
      connections are always available on the shield side and are mapped
      accordingly, but in these very rare combinations, missing connections
      from shield to board connectors lead to missing functionalities
      solely in hardware. You need to know that. Boards affected by
      this are included in the last columns as a special case.

      .. include:: grove_gpios_rpipico_header.rsti

PWM mapping
-----------

Not all boards provide a dedicated PWM channel for the output of a variable
average value of voltage or current over time on all digital lines. The
corresponding mapping is always board or SOC specific. In addition to the
**PWM signal line mapping**, the valid references to the PWM function units
in the SOC or on the board are therefore also defined as **Grove PWM Labels**.

The following tables reflects the currently supported boards, but this list
will be growing up with further development and maintenance. This list must
not be complete.

.. tabs::

   .. group-tab:: STMicroelectronics

      .. tabs::

         .. group-tab:: ``nucleo_f303re//bbe``

            This is based on the Bridle extended board
            |bridle:board:nucleo_f303re| and its
            :dtcompatible:`arduino-header-r3`.

            .. include:: grove_pwms-nucleo_f303re_bbe.rsti

         .. group-tab:: ``nucleo_f401re//bbe``

            This is based on the Bridle extended board
            |bridle:board:nucleo_f401re| and its
            :dtcompatible:`arduino-header-r3`.

            .. include:: grove_pwms-nucleo_f401re_bbe.rsti

         .. group-tab:: ``nucleo_f413zh``

            This is based on the Zephyr board |zephyr:board:nucleo_f413zh|
            or the Bridle extended board |bridle:board:nucleo_f413zh|
            and its :dtcompatible:`arduino-header-r3`.

            .. include:: grove_pwms-nucleo_f413zh.rsti

         .. group-tab:: ``nucleo_f746zg``

            This is based on the Zephyr board |zephyr:board:nucleo_f746zg|
            or the Bridle extended board |bridle:board:nucleo_f746zg|
            and its :dtcompatible:`arduino-header-r3`.

            .. include:: grove_pwms-nucleo_f746zg.rsti

         .. group-tab:: ``nucleo_f767zi``

            This is based on the Zephyr board |zephyr:board:nucleo_f767zi|
            or the Bridle extended board |bridle:board:nucleo_f767zi|
            and its :dtcompatible:`arduino-header-r3`.

            .. include:: grove_pwms-nucleo_f767zi.rsti

   .. group-tab:: NXP Semiconductors

      .. tabs::

         .. group-tab:: ``mimxrt1010_evk//bbe``

            This is based on the Bridle extended board
            |bridle:board:mimxrt1010_evk| and its
            :dtcompatible:`arduino-header-r3`.

            .. note::

               This board shares many signals on this |Laced Grove Signal Interface|
               with other on-board function units, e.g. audio codec and sensors or
               the SPI Flash (when populated). Check your current board configuration
               with the hardware user manual and/or schematic if you need to change
               jumper or solder bridge setups for proper usage.

            .. include:: grove_attention-mimxrt1010_evk.rsti

            .. include:: grove_pwms-mimxrt1010_evk_bbe.rsti

         .. group-tab:: ``mimxrt1060_evk(b)``

            This is based on the Zephyr board |zephyr:board:mimxrt1060_evk|
            or the Bridle extended board |bridle:board:mimxrt1060_evk|
            and its :dtcompatible:`arduino-header-r3`.

            .. note::

               This board shares many signals on this |Laced Grove Signal Interface|
               with other on-board function units, e.g. camera and display or the
               M.2 and TF/SD-Card connectors. Check your current board configuration
               with the hardware user manual and/or schematic if you need to change
               jumper or solder bridge setups for proper usage.

            .. include:: grove_pwms-mimxrt1060_evk.rsti

   .. group-tab:: Atmel Semiconductors

      .. tabs::

         .. group-tab:: ``arduino_zero//bbe``

            This is based on the Bridle extended board
            |bridle:board:arduino_zero| and its
            :dtcompatible:`arduino-header-r3`.

            .. include:: grove_note-arduino_zero.rsti

            .. include:: grove_pwms-arduino_zero_bbe.rsti

         .. group-tab:: ``seeeduino_cm0``

            This is based on the Bridle board |bridle:board:seeeduino_cm0|
            and its :dtcompatible:`arduino-header-r3`.

            .. include:: grove_note-arduino_zero.rsti

            .. include:: grove_pwms-seeeduino_cm0.rsti

         .. group-tab:: ``seeeduino_lotus``

            This is based on the Bridle board |bridle:board:seeeduino_lotus|
            and its :dtcompatible:`arduino-header-r3`.

            .. include:: grove_note-arduino_zero.rsti

            .. include:: grove_pwms-seeeduino_lotus.rsti

         .. group-tab:: ``seeeduino_xiao``

            This is based on the Zephyr board |zephyr:board:seeeduino_xiao|
            or the Bridle extended board |bridle:board:seeeduino_xiao|
            and its :dtcompatible:`seeed,xiao-gpio`.

            .. include:: grove_note-seeeduino_xiao.rsti

            .. include:: grove_pwms-seeeduino_xiao.rsti

         .. group-tab:: ``xiao_samd21``

            This is based on the Bridle board |bridle:board:xiao_samd21|
            and its :dtcompatible:`seeed,xiao-gpio`.

            .. include:: grove_note-seeeduino_xiao.rsti

            .. include:: grove_pwms-xiao_samd21.rsti

   .. group-tab:: Raspberry Pi (2)

      .. tabs::

         .. group-tab:: ``rpi_pico2//bbe``

            This is based on the Bridle extended board
            |bridle:board:rpi_pico2| and its
            :dtcompatible:`raspberrypi,pico-header-r3`.

            .. include:: grove_note-rpi_pico.rsti

            .. include:: grove_pwms-rpi_pico.rsti

         .. group-tab:: ``rpi_pico//bbe``

            This is based on the Bridle extended board
            |bridle:board:rpi_pico| and its
            :dtcompatible:`raspberrypi,pico-header-r3`.

            .. include:: grove_note-rpi_pico.rsti

            .. include:: grove_pwms-rpi_pico.rsti

         .. group-tab:: ``waveshare_rp2040_eth``

            This is based on the Bridle board |RP2040-ETH|
            and its :dtcompatible:`raspberrypi,pico-header-r3`
            with reduced connections.

            .. include:: grove_note-waveshare_rp2040_eth.rsti

            .. include:: grove_pwms-waveshare_rp2040_eth.rsti

         .. group-tab:: ``waveshare_rp2040_lcd_0_96``

            This is based on the Bridle board |RP2040-LCD-0.96|
            and its :dtcompatible:`raspberrypi,pico-header-r3`.

            .. include:: grove_note-rpi_pico.rsti

            .. include:: grove_pwms-rpi_pico.rsti

         .. group-tab:: ``waveshare_rp2040_plus``

            This is based on the Bridle board |RP2040-Plus|
            and its :dtcompatible:`raspberrypi,pico-header-r3`.

            .. include:: grove_note-rpi_pico.rsti

            .. include:: grove_pwms-rpi_pico.rsti

         .. group-tab:: ``waveshare_rp2350_can``

            This is based on the Bridle board |RP2350-CAN|
            and its :dtcompatible:`raspberrypi,pico-header-r3`.

            .. include:: grove_note-rpi_pico.rsti

            .. include:: grove_pwms-rpi_pico.rsti

         .. group-tab:: ``xiao_rp2040``

            This is based on the Zephyr board |zephyr:board:xiao_rp2040|
            or the Bridle extended board |bridle:board:xiao_rp2040|
            and its :dtcompatible:`seeed,xiao-gpio`.

            .. include:: grove_note-xiao_rp2040.rsti

            .. include:: grove_pwms-xiao_rp2040.rsti

         .. group-tab:: ``xiao_rp2350``

            This is based on the Zephyr board |zephyr:board:xiao_rp2350|
            or the Bridle extended board |bridle:board:xiao_rp2350|
            and its :dtcompatible:`seeed,xiao-gpio`.

            .. include:: grove_note-xiao_rp2350.rsti

            .. include:: grove_pwms-xiao_rp2350.rsti

.. |pwm| replace:: :code:`<&pwm …>`
.. |CHA| replace:: :s:`CHA`
.. |CHB| replace:: :s:`CHB`

Programming
===========

Grove Base Shield
-----------------

Set ``-DSHIELD=seeed_grove_base_v2`` or ``-DSHIELD=seeed_grove_base_v1``
when you invoke ``west build`` or ``cmake`` in your Zephyr application. For
example:

#. :ref:`grove_base_shield_v2` on |zephyr:board:mimxrt1060_evk| or
   |bridle:board:mimxrt1060_evk|:

    .. zephyr-app-commands::
       :app: bridle/samples/helloshell
       :build-dir: helloshell-seeed_grove_base_v2
       :board: mimxrt1060_evk@B/mimxrt1062/qspi
       :shield: "seeed_grove_base_v2"
       :goals: flash
       :west-args: -p
       :host-os: unix

    .. zephyr-app-commands::
       :app: bridle/samples/helloshell
       :build-dir: helloshell-seeed_grove_base_v2
       :board: mimxrt1060_evk@B/mimxrt1062/qspi/bbe
       :shield: "seeed_grove_base_v2"
       :goals: flash
       :west-args: -p
       :host-os: unix

#. :ref:`grove_base_shield_v13` or :ref:`grove_base_shield_v12` on
   |zephyr:board:mimxrt1060_evk| or |bridle:board:mimxrt1060_evk|:

    .. zephyr-app-commands::
       :app: bridle/samples/helloshell
       :build-dir: helloshell-seeed_grove_base_v1
       :board: mimxrt1060_evk@B/mimxrt1062/qspi
       :shield: "seeed_grove_base_v1"
       :goals: flash
       :west-args: -p
       :host-os: unix

    .. zephyr-app-commands::
       :app: bridle/samples/helloshell
       :build-dir: helloshell-seeed_grove_base_v1
       :board: mimxrt1060_evk@B/mimxrt1062/qspi/bbe
       :shield: "seeed_grove_base_v1"
       :goals: flash
       :west-args: -p
       :host-os: unix

Grove Base Shield for XIAO
--------------------------

Set ``-DSHIELD=seeed_grove_xiao_v1`` when you invoke ``west build``
or ``cmake`` in your Zephyr application. For example:

#. :ref:`grove_base_shield_xiao_v1` on |zephyr:board:seeeduino_xiao| or
   |bridle:board:seeeduino_xiao| or |bridle:board:xiao_samd21|:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_xiao_v1
      :board: seeeduino_xiao/samd21g18a
      :shield: "seeed_grove_xiao_v1"
      :goals: flash
      :west-args: -p
      :host-os: unix

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_xiao_v1
      :board: seeeduino_xiao/samd21g18a/bbe
      :shield: "seeed_grove_xiao_v1"
      :goals: flash
      :west-args: -p
      :host-os: unix

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_xiao_v1
      :board: xiao_samd21/samd21g18a
      :shield: "seeed_grove_xiao_v1"
      :goals: flash
      :west-args: -p
      :host-os: unix

Grove Basic Kit for Raspberry Pi Pico 2
---------------------------------------

Set ``-DSHIELD=seeed_grove_rpipico_v1`` when you invoke ``west build``
or ``cmake`` in your Zephyr application. For example:

#. :ref:`grove_rpipico_shield_v1` on |bridle:board:rpi_pico2| as |RPi Pico 2|:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_rpipico_v1
      :board: rpi_pico2/rp2350a/hazard3_0/bbe
      :shield: "seeed_grove_rpipico_v1"
      :goals: flash
      :west-args: -p
      :host-os: unix

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_rpipico_v1
      :board: rpi_pico2/rp2350a/m33_0/bbe
      :shield: "seeed_grove_rpipico_v1"
      :goals: flash
      :west-args: -p
      :host-os: unix

#. :ref:`grove_rpipico_shield_v1` on |bridle:board:rpi_pico2| as |RPi Pico 2W|:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_rpipico_v1
      :board: rpi_pico2/rp2350a/m33_0/w/bbe
      :shield: "seeed_grove_rpipico_v1"
      :snippets: "wifi-ip"
      :goals: flash
      :west-args: -p
      :host-os: unix

Grove Basic Kit for Raspberry Pi Pico
-------------------------------------

Set ``-DSHIELD=seeed_grove_rpipico_v1`` when you invoke ``west build``
or ``cmake`` in your Zephyr application. For example:

#. :ref:`grove_rpipico_shield_v1` on |bridle:board:rpi_pico| as |RPi Pico|:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_rpipico_v1
      :board: rpi_pico/rp2040/bbe
      :shield: "seeed_grove_rpipico_v1"
      :goals: flash
      :west-args: -p
      :host-os: unix

#. :ref:`grove_rpipico_shield_v1` on |bridle:board:rpi_pico| as |RPi Pico W|:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_rpipico_v1
      :board: rpi_pico/rp2040/w/bbe
      :shield: "seeed_grove_rpipico_v1"
      :snippets: "wifi-ip"
      :goals: flash
      :west-args: -p
      :host-os: unix

References
**********

.. target-notes::
