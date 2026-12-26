.. _cytron_maker_nano_rp2040:

Cytron Maker Nano RP2040
########################

The `RP2040 SoC`_ by Raspberry Pi Ltd. is a small and low-cost 32-bit dual-core
ARM Cortex-M0+ microcontroller, well suited for versatile board designs. The
Cytron Maker RP2040 board series based on this microcontroller offers a wide
range of boards that differ in size, features and interfaces for communication,
input and output.

Board Overview
**************

Hardware
========

.. include:: hardware.rsti

Positions
=========

.. include:: positions.rsti

Pinouts
=======

The peripherals of the `RP2040 SoC`_ can be routed to various pins on
the board. The configuration of these routes can be modified through
:external+zephyr:ref:`DTS <devicetree>`. Please refer to the datasheet
to see the possible routings for each peripheral. The default assignments
for the board are defined below.

.. include:: pinouts.rsti

Supported Features
******************

Similar to the |zephyr:board:rpi_pico|, the board configuration supports the
following hardware features:

.. list-table:: Hardware Features Supported by Zephyr
   :class: longtable
   :align: center
   :header-rows: 1

   * - Peripheral
     - Kconfig option
     - Devicetree compatible
     - Zephyr API
   * - PINCTRL
     - :kconfig:option:`CONFIG_PINCTRL`
     - :dtcompatible:`raspberrypi,pico-pinctrl`
     - :external+zephyr:ref:`pinctrl_api`
   * - GPIO
     - :kconfig:option:`CONFIG_GPIO`
     - :dtcompatible:`raspberrypi,pico-gpio`
     - :external+zephyr:ref:`gpio_api`
   * - UART
     - :kconfig:option:`CONFIG_SERIAL`
     - | :dtcompatible:`raspberrypi,pico-uart`
       | :dtcompatible:`arm,pl011`
     - :external+zephyr:ref:`uart_api`
   * - UDC (USB Device Controller)
     - :kconfig:option:`CONFIG_USB_DEVICE_STACK_NEXT`
     - :dtcompatible:`raspberrypi,pico-usbd`
     - :external+zephyr:ref:`usb_device_next_api`
   * - I2C
     - :kconfig:option:`CONFIG_I2C`
     - :dtcompatible:`raspberrypi,pico-i2c`
     - :external+zephyr:ref:`i2c_api`
   * - SPI
     - :kconfig:option:`CONFIG_SPI`
     - | :dtcompatible:`raspberrypi,pico-spi`
       | :dtcompatible:`arm,pl022`
     - :external+zephyr:ref:`spi_api`
   * - PWM
     - :kconfig:option:`CONFIG_PWM`
     - :dtcompatible:`raspberrypi,pico-pwm`
     - :external+zephyr:ref:`pwm_api`
   * - ADC
     - :kconfig:option:`CONFIG_ADC`
     - :dtcompatible:`raspberrypi,pico-adc`
     - :external+zephyr:ref:`adc_api`
   * - Temperature (Sensor)
     - :kconfig:option:`CONFIG_SENSOR`
     - :dtcompatible:`raspberrypi,pico-temp`
     - :external+zephyr:ref:`sensor`
   * - RTC
     - :kconfig:option:`CONFIG_RTC`
     - :dtcompatible:`raspberrypi,pico-rtc`
     - :external+zephyr:ref:`rtc_api`
   * - Timer (Counter)
     - :kconfig:option:`CONFIG_COUNTER`
     - :dtcompatible:`raspberrypi,pico-timer`
     - :external+zephyr:ref:`counter_api`
   * - Watchdog Timer (WDT)
     - :kconfig:option:`CONFIG_WATCHDOG`
     - :dtcompatible:`raspberrypi,pico-watchdog`
     - :external+zephyr:ref:`watchdog_api`
   * - Flash
     - :kconfig:option:`CONFIG_FLASH`
     - :dtcompatible:`raspberrypi,pico-flash-controller`
     - :external+zephyr:ref:`flash_api` and
       :external+zephyr:ref:`flash_map_api`
   * - PIO
     - :kconfig:option:`CONFIG_PIO_RPI_PICO`
     - :dtcompatible:`raspberrypi,pico-pio`
     - N/A
   * - UART (PIO)
     - :kconfig:option:`CONFIG_SERIAL`
     - :dtcompatible:`raspberrypi,pico-uart-pio`
     - :external+zephyr:ref:`uart_api`
   * - SPI (PIO)
     - :kconfig:option:`CONFIG_SPI`
     - :dtcompatible:`raspberrypi,pico-spi-pio`
     - :external+zephyr:ref:`spi_api`
   * - DMA
     - :kconfig:option:`CONFIG_DMA`
     - :dtcompatible:`raspberrypi,pico-dma`
     - :external+zephyr:ref:`dma_api`
   * - HWINFO
     - :kconfig:option:`CONFIG_HWINFO`
     - N/A
     - :external+zephyr:ref:`hwinfo_api`
   * - VREG
     - :kconfig:option:`CONFIG_REGULATOR`
     - :dtcompatible:`raspberrypi,core-supply-regulator`
     - :external+zephyr:ref:`regulator_api`
   * - RESET
     - :kconfig:option:`CONFIG_RESET`
     - :dtcompatible:`raspberrypi,pico-reset`
     - :external+zephyr:ref:`reset_api`
   * - CLOCK
     - :kconfig:option:`CONFIG_CLOCK_CONTROL`
     - | :dtcompatible:`raspberrypi,pico-clock-controller`
       | :dtcompatible:`raspberrypi,pico-clock`
     - :external+zephyr:ref:`clock_control_api`
   * - NVIC
     - N/A
     - :dtcompatible:`arm,v6m-nvic`
     - Nested Vector :external+zephyr:ref:`interrupts_v2` Controller
   * - SYSTICK
     - N/A
     - :dtcompatible:`arm,armv6m-systick`
     -

Other hardware features are not currently supported by Zephyr. The default
configuration can be found in the different Kconfig files:

.. zephyr-keep-sorted-start re(^\* :bridle_file:`\w)

* :bridle_file:`boards/cytron/maker_nano_rp2040/cytron_maker_nano_rp2040_defconfig`

.. zephyr-keep-sorted-stop

Board Configurations
====================

The board can be configured for the following different use cases.

.. rubric:: :command:`west build -b cytron_maker_nano_rp2040`

Use the serial port UART0 on the edge header as
Zephyr console and for the shell.

.. rubric:: :command:`west build -b cytron_maker_nano_rp2040 -S usb-console`

Use the native USB device port with CDC-ACM as
Zephyr console and for the shell.

Connections and IOs
===================

The `Cytron Marketplace`_ has detailed information about board connections.
Download the schematics or datasheets linked above for more details. The pinout diagrams can also be found there.

.. _cytron_maker_nano_rp2040_grove_if:

Laced Grove Signal Interface
----------------------------

The board offers the option of connecting hardware modules via a variety of
|Grove connectors|. These are provided by a specific interface for general
signal mapping, the |Laced Grove Signal Interface|.

The following mappings are available:

.. zephyr-keep-sorted-start re(^\* \|\w)

* ``grove_gpios``: GPIO mapping
* ``grove_pwms``: PWM mapping

.. zephyr-keep-sorted-stop

In addition to the |Arduino Nano| header, there are also 2 |Grove connectors| (Qwiic/STEMMA QT).

.. tabs::

   .. group-tab:: GPIO mapping ``grove_gpios``

      This is the **GPIO signal line mapping** from the `Arduino Nano R3`_
      header bound with :dtcompatible:`arduino-nano-header` to the set
      of |Grove connectors| provided as |Laced Grove Signal Interface|.

      **This list may not be stable!**

      .. include:: grove_gpios.rsti

   .. group-tab:: PWM mapping ``grove_pwms``

      The corresponding mapping is always board- or SoC-specific.
      In addition to the **PWM signal line mapping**, the valid
      references to the PWM function units in the SoC or on the
      board are therefore also defined as **Grove PWM Labels**.
      The following table reflects the currently supported mapping
      for :code:`cytron_maker_nano_rp2040`, but this list will
      grow with further development and maintenance.

      **This list may not be complete or stable!**

      .. include:: grove_pwms.rsti

.. _cytron_maker_nano_rp2040_grove_sockets:

Grove Sockets
-------------

.. include:: /includes/grove_sockets.rsti

.. list-table::
   :align: center
   :header-rows: 1

   * - Socket
     - Connector
     - SIG0
     - SIG1
     - Functions
   * - ``grove_d0``
     - Maker Port 0
     - GP1 (RX)
     - GP0 (TX)
     - GPIO, PWM (PWM0), UART (UART0)
   * - ``grove_d15``
     - Maker Port 1
     - GP27 (SCL)
     - GP26 (SDA)
     - GPIO, PWM (PWM5), I2C (I2C1)

The sockets can also be addressed by their bus, as ``grove_uart_socket`` and
``grove_i2c_socket``.

UART0 is also the default Zephyr console. To use ``grove_d0`` for a module, move
the console to USB with the :ref:`snippet-usb-console`.

UART modules are accepted with a warning, but their devicetree nodes are not
generated yet. ADC is not available on the sockets yet.

Both PWM signals of a socket have the same period, because they come from the same PWM
slice.

For example, to build for a Grove LED on ``grove_d15``:

.. zephyr-app-commands::
   :app: zephyr/samples/hello_world
   :build-dir: cytron_maker_nano_rp2040
   :board: cytron_maker_nano_rp2040
   :gen-args: -DRIG=grove_led:socket=grove_d15
   :west-args: -p
   :goals: build
   :compact:

System Clock
============

The `RP2040 <RP2040 SoC_>`_ MCU is configured to use the 12㎒ external crystal,
with the on-chip PLL generating the 125㎒ system clock. The internal AHB and
APB units are set up in the same way as the upstream `Raspberry Pi Pico C/C++
SDK`_ libraries.

GPIO (PWM) Ports
================

The `RP2040 <RP2040 SoC_>`_ MCU has 1 GPIO cell which covers all I/O pads and
8 PWM function units, each with 2 channels, besides a dedicated Timer unit. Almost
all 16 PWM channels are available on the edge connectors, although some
channels are occupied by special signals if their function is enabled. The
PWM3 channel A is used for the on-board piezo buzzer.

ADC/TS Ports
============

The `RP2040 <RP2040 SoC_>`_ MCU has 1 ADC with 4 channels and an additional
fifth channel for the on-chip temperature sensor (TS). The ADC channels 0-3
are available on the |Arduino Nano| header, channels 0-1 also on one of the
two Qwiic / STEMMA QT compatible connectors, but this is not the default pin
operation.

The external voltage reference ADC_VREF is directly connected to the 3.3V
power supply.

SPI Port
========

The `RP2040 <RP2040 SoC_>`_ MCU has 2 SPIs. The serial bus SPI0 is connected to
external devices over GP19 (MOSI), GP16 (MISO), GP18 (SCK), and GP17 (CSn)
on the |Arduino Nano| header. SPI1 is not available in any default setup.

I2C Port
========

The `RP2040 <RP2040 SoC_>`_ MCU has 2 I2Cs. The serial buses I2C0 and I2C1 are
connected to external devices over GP12 (I2C0_SDA), GP13 (I2C0_SCL),
GP26 (I2C1_SDA), and GP27 (I2C1_SCL) on the |Arduino Nano| header.

Serial Port
===========

The `RP2040 <RP2040 SoC_>`_ MCU has 2 UARTs. One of the UARTs (UART0) is
connected to external devices over GP0 (TX) and GP1 (RX) on the |Arduino Nano|
header and is the Zephyr console.

USB Device Port
===============

The `RP2040 <RP2040 SoC_>`_ MCU has a (native) USB device port that can be used
to communicate with a host PC. See the
:external+zephyr:zephyr:code-sample-category:`usb` sample applications for more,
such as the :external+zephyr:zephyr:code-sample:`usb-cdc-acm` sample, which sets
up a virtual serial port that echoes characters back to the host PC. As an
alternative to the default Zephyr console on the serial port, the Bridle
:ref:`snippet-usb-console` can be used to enable
:external+zephyr:ref:`usb_device_cdc_acm` and switch the console to USB:

   .. container:: highlight-console notranslate literal-block

      .. parsed-literal::

         USB device idVendor=\ |cytron_maker_nano_rp2040_VID|, idProduct=\ |cytron_maker_nano_rp2040_PID_CON|, bcdDevice=\ |cytron_maker_nano_rp2040_BCD_CON|
         USB device strings: Mfr=1, Product=2, SerialNumber=3
         Product: |cytron_maker_nano_rp2040_PStr_CON|
         Manufacturer: |cytron_maker_nano_rp2040_VStr|
         SerialNumber: BF002B12140C620C

.. include:: /includes/rpi_cytron_urb_pid_list.txt

Programmable I/O (PIO)
**********************

The `RP2040 SoC`_ comes with two PIO peripherals. These are two simple
co-processors that are designed for I/O operations. The PIOs run a custom
instruction set, generated from a custom assembly language. PIO programs
are assembled using :program:`pioasm`, a tool provided by Raspberry Pi.
Further information can be found in the `Raspberry Pi Pico C/C++ SDK`_
document, section titled :emphasis:`"Using PIOASM, the PIO Assembler"`.

Zephyr does not (currently) assemble PIO programs. Rather, they should be
manually assembled and embedded in source code. An example of how this is done
can be found at :zephyr_file:`drivers/serial/uart_rpi_pico_pio.c` or
:zephyr_file:`drivers/spi/spi_rpi_pico_pio.c`.

Programming and Debugging
*************************

Flashing
========

The board can only be flashed with a UF2 file. There is no SWD connector.

Using UF2
---------

By default, building an application for the board will generate a
:file:`build/zephyr/zephyr.uf2` file. If the board is powered on with
the :kbd:`BOOTSEL` button pressed, it will appear on the host as a mass
storage device:

   .. container:: highlight-console notranslate literal-block

      .. parsed-literal::

         USB device idVendor=\ |rpi_VID|, idProduct=\ |rpi_rp2040_PID|, bcdDevice=\ |rpi_rp2040_BCD|
         USB device strings: Mfr=1, Product=2, SerialNumber=0
         Product: |rpi_rp2040_PStr|
         Manufacturer: |rpi_VStr|
         SerialNumber: E0C9125B0D9B

The UF2 file should be dragged and dropped or copied on the command line to the
device, which will then flash the board.

RP2040 Boot-ROM
---------------

Each `RP2040 SoC`_ ships with the `UF2 compatible <UF2 bootloader_>`_ bootloader
pico-bootrom-rp2040_, supported natively in silicon. The full source for the
RP2040 bootrom at pico-bootrom-rp2040_ includes versions B0, B1 and B2 of
the bootrom, which correspond to the same silicon revisions, respectively.

Note that every time you build a program for the RP2040, the Pico SDK selects
an appropriate second stage bootloader based on the external QSPI Flash type
given by the board configuration you are building for. There
are |several versions of boot2|_ for different flash chips, and each one is
exactly 256 bytes of code, which is put right at the start of the eventual
program binary. In Zephyr, the :code:`boot2` versions are part of the
`Raspberry Pi Pico HAL`_ module. Possible selections:

:|CONFIG_RP2_FLASH_AT25SF128A|: |boot2_at25sf128a.S|_
:|CONFIG_RP2_FLASH_GENERIC_03H|: |boot2_generic_03h.S|_
:|CONFIG_RP2_FLASH_IS25LP080|: |boot2_is25lp080.S|_
:|CONFIG_RP2_FLASH_W25Q080|: |boot2_w25q080.S|_
:|CONFIG_RP2_FLASH_W25X10CL|: |boot2_w25x10cl.S|_

The board sets this option to |CONFIG_RP2_FLASH_W25Q080|.

Further information can be found in the `RP2040 Datasheet`_, sections
titled :emphasis:`"Bootrom"` and :emphasis:`"Processor Controlled Boot Sequence"`
or Brian Starkey's blog article `Pico serial bootloader`_.

Debugging
=========

The board does not provide any SWD connector, so debugging software
is not possible.

Basic Samples
*************

LED Blinky and Fade
===================

.. include:: blinky_fade.rsti

Hello Shell with USB-CDC/ACM Console
====================================

.. include:: helloshell.rsti

More Samples
************

Input dump with USB-CDC/ACM Console
===================================

.. include:: input_dump.rsti

Sounds from the speaker with USB-CDC/ACM Console
================================================

.. include:: buzzer.rsti

Display Test and Demonstration
==============================

.. include:: display.rsti

References
**********

.. target-notes::
