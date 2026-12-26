.. _cytron_maker_pi_rp2040:

Cytron Maker Pi RP2040
######################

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

.. _cytron_maker_pi_rp2040_positions:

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

* :bridle_file:`boards/cytron/maker_pi_rp2040/cytron_maker_pi_rp2040_defconfig`

.. zephyr-keep-sorted-stop

Board Configurations
====================

The board can be configured for the following different use cases.

.. rubric:: :command:`west build -b cytron_maker_pi_rp2040`

Use the serial port UART0 on the Grove connector D1 as
Zephyr console and for the shell.

.. rubric:: :command:`west build -b cytron_maker_pi_rp2040 -S usb-console`

Use the native USB device port with CDC-ACM as
Zephyr console and for the shell.

Connections and IOs
===================

The `Cytron Marketplace`_ has detailed information about board connections.
Download the schematics or datasheets linked above for more details. The pinout diagrams can also be found there.

.. _cytron_maker_pi_rp2040_grove_if:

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

In addition to the on-board header for DC and servo motors,
there are also 7 |Grove connectors| (Qwiic/STEMMA QT).

.. tabs::

   .. group-tab:: GPIO mapping ``grove_gpios``

      This is the **GPIO signal line mapping** from the `RP2040 SoC`_
      to the set of |Grove connectors| provided as |Laced Grove Signal
      Interface|.

      **This list may not be stable!**

      .. include:: grove_gpios.rsti

   .. group-tab:: PWM mapping ``grove_pwms``

      The corresponding mapping is always board- or SoC-specific.
      In addition to the **PWM signal line mapping**, the valid
      references to the PWM function units in the SoC or on the
      board are therefore also defined as **Grove PWM Labels**.
      The following table reflects the currently supported mapping
      for :code:`cytron_maker_pi_rp2040`, but this list will
      grow with further development and maintenance.

      **This list may not be complete or stable!**

      .. include:: grove_pwms.rsti

.. _cytron_maker_pi_rp2040_grove_sockets:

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
   * - ``grove_d1``
     - Grove 1
     - GP1 (RX)
     - GP0 (TX)
     - GPIO, PWM (PWM0), UART (UART0)
   * - ``grove_d3``
     - Grove 2
     - GP3
     - GP2
     - GPIO, PWM (PWM1)
   * - ``grove_d5``
     - Grove 3
     - GP5
     - GP4
     - GPIO, PWM (PWM2)
   * - ``grove_d17``
     - Grove 4
     - GP17 (SCL)
     - GP16 (SDA)
     - GPIO, PWM (PWM0), I2C (I2C0)
   * - ``grove_d26``
     - Grove 5
     - GP26 (A0)
     - GP6
     - GPIO, PWM (PWM5 and PWM3), ADC on SIG0
   * - ``grove_d27``
     - Grove 6
     - GP27 (A1)
     - GP26 (A0)
     - GPIO, PWM (PWM5), ADC
   * - ``grove_d28``
     - Grove 7
     - GP28 (A2)
     - GP7
     - GPIO, PWM (PWM6 and PWM3), ADC on SIG0

Two of the sockets can also be addressed by their bus: ``grove_d1`` as
``grove_uart_socket`` and ``grove_d17`` as ``grove_i2c_socket``.

Some pins have a second use:

- UART0 is also the default Zephyr console. To use ``grove_d1`` for a module,
  move the console to USB with the :ref:`snippet-usb-console`.
- ``grove_d3`` and ``grove_d5`` are on the pins of SPI0. Use them only if the
  application does not use SPI0.
- ``grove_d26`` and ``grove_d27`` share GP26.
- GP7 on ``grove_d28`` also drives the on-board LED.

UART modules are accepted with a warning, but their devicetree nodes are not
generated yet.

Some PWM signals share a channel, so only one of them can be used: ``grove_d1`` with
``grove_d17``, ``grove_d26`` and ``grove_d27`` with the motors, and SIG0 of
``grove_d28`` with a servo. Signals from the same PWM slice, like PWM0, have the same
period.

For example, to build for a Grove LED on ``grove_d17``:

.. zephyr-app-commands::
   :app: zephyr/samples/hello_world
   :build-dir: cytron_maker_pi_rp2040
   :board: cytron_maker_pi_rp2040
   :gen-args: -DRIG=grove_led:socket=grove_d17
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
8 PWM function units, each with 2 channels, besides a dedicated Timer unit. The
channels PWM4 A to PWM5 B are reserved for the on-board DC motor H-bridge
driver, and PWM6 A to PWM7 B for driving servo motors. The channel PWM3 A
is used for the on-board piezo buzzer.

ADC/TS Ports
============

The `RP2040 <RP2040 SoC_>`_ MCU has 1 ADC with 4 channels and an additional
fifth channel for the on-chip temperature sensor (TS). Only the ADC channels
0-2 are available, on three of the seven Grove compatible connectors. ADC
channel 3 is used for internal on-board voltage monitoring.

The external voltage reference ADC_VREF is directly connected to the 3.3V
power supply.

SPI Port
========

The `RP2040 <RP2040 SoC_>`_ MCU has 2 SPIs. The serial bus SPI0 is connected to
external devices over GP3 (MOSI), GP4 (MISO), GP2 (SCK), and GP5 (CSn) by two
Grove compatible connectors. SPI1 is not available in any default setup.

I2C Port
========

The `RP2040 <RP2040 SoC_>`_ MCU has 2 I2Cs. The serial bus I2C0 is
connected to external devices over GP16 (I2C0_SDA) and GP17 (I2C0_SCL) by
default. Alternatively, I2C0 can be connected over GP4 (I2C0_SDA) and
GP5 (I2C0_SCL), and I2C1 over GP2 (I2C1_SDA) and GP3 (I2C1_SCL), all of them on
the Grove compatible connectors.

Serial Port
===========

The `RP2040 <RP2040 SoC_>`_ MCU has 2 UARTs. One of the UARTs (UART0) is
connected to external devices over GP0 (TX) and GP1 (RX) on one of
the Grove compatible connectors and is the Zephyr console.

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

         USB device idVendor=\ |cytron_maker_pi_rp2040_VID|, idProduct=\ |cytron_maker_pi_rp2040_PID_CON|, bcdDevice=\ |cytron_maker_pi_rp2040_BCD_CON|
         USB device strings: Mfr=1, Product=2, SerialNumber=3
         Product: |cytron_maker_pi_rp2040_PStr_CON|
         Manufacturer: |cytron_maker_pi_rp2040_VStr|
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

Using UF2
---------

If you don't have an SWD adapter, you can flash the board with a UF2 file.
By default, building an application for this board will generate a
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

Using SEGGER J-Link
-------------------

You can flash the board with a SEGGER J-Link debug probe as described in
:external+zephyr:ref:`Building, Flashing and Debugging <west-flashing>`.

Here is an example of building and flashing the
:external+zephyr:zephyr:code-sample:`blinky` application:

   .. zephyr-app-commands::
      :app: zephyr/samples/basic/blinky
      :build-dir: cytron_maker_pi_rp2040
      :board: cytron_maker_pi_rp2040/rp2040
      :flash-args: -r jlink
      :west-args: -p
      :goals: flash

Using OpenOCD
-------------

To use `PicoProbe`_ or `Raspberry Pi Debug Probe`_, you must configure
:program:`udev`. Create a file in :file:`/etc/udev.rules.d` with any name,
and write the line below:

   .. container:: highlight highlight-none notranslate literal-block

      .. parsed-literal::

         ATTRS{idVendor}=="2e8a", ATTRS{idProduct}=="0004", MODE="660", GROUP="plugdev", TAG+="uaccess"
         ATTRS{idVendor}=="2e8a", ATTRS{idProduct}=="000c", MODE="660", GROUP="plugdev", TAG+="uaccess"

This example is valid if the user is a member of the :code:`plugdev`
group.

The board has an SWD interface that can be used to program and debug the
on-board RP2040. This interface can be utilized by OpenOCD. To use it
with the RP2040, OpenOCD version 0.12.0 or later is needed. If you are using a
Debian-based system (including Raspberry Pi OS, Ubuntu, and more), using the
`pico_setup.sh`_ script is a convenient way to set up the forked version of
OpenOCD. Depending on the interface used (such as J-Link), you might need to
check out a branch that supports this interface before proceeding. Build
and install OpenOCD as described in the README.

Here is an example of building and flashing the
:external+zephyr:zephyr:code-sample:`blinky` application:

   .. zephyr-app-commands::
      :app: zephyr/samples/basic/blinky
      :build-dir: cytron_maker_pi_rp2040
      :board: cytron_maker_pi_rp2040/rp2040
      :gen-args: \
                 -DOPENOCD=/usr/local/bin/openocd \
                 -DOPENOCD_DEFAULT_PATH=/usr/local/share/openocd/scripts \
                 -DCYTRON_RP2040_DEBUG_ADAPTER=picoprobe
      :west-args: -p
      :flash-args: -r openocd
      :goals: flash

Set the environment variables :strong:`OPENOCD` to
:file:`/usr/local/bin/openocd` and :strong:`OPENOCD_DEFAULT_PATH` to
:file:`/usr/local/share/openocd/scripts`. This should work with the OpenOCD
that was installed with the default configuration. This configuration also
works with an environment that is set up by the `pico_setup.sh`_ script.

:strong:`CYTRON_RP2040_DEBUG_ADAPTER` specifies what debug adapter is
used for debugging. If :strong:`CYTRON_RP2040_DEBUG_ADAPTER` is not
assigned, :dfn:`cmsis-dap` is used by default. The other supported adapters
are :dfn:`picoprobe`, :dfn:`raspberrypi-swd`, :dfn:`jlink` and
:dfn:`blackmagicprobe`. How to connect :dfn:`picoprobe` and
:dfn:`raspberrypi-swd` is described in `Getting Started Guide with Raspberry
Pi Pico`_. Any other SWD debug adapter may also work with this configuration.
The value of :strong:`CYTRON_RP2040_DEBUG_ADAPTER` is cached, so it can
be omitted from :program:`west flash` and :program:`west debug` if it was
previously set while running :program:`west build`.
:strong:`CYTRON_RP2040_DEBUG_ADAPTER` is used in an argument to OpenOCD as
:code:`"source [find interface/${CYTRON_RP2040_DEBUG_ADAPTER}.cfg]"`. Thus,
:strong:`CYTRON_RP2040_DEBUG_ADAPTER` needs to be assigned the file name of
the debug adapter.

You can also flash the board with the following command that directly calls
OpenOCD (assuming a SEGGER J-Link adapter is used):

.. code-block:: console

   $ openocd -f interface/jlink.cfg    \
             -c 'transport select swd' \
             -f target/rp2040.cfg      \
             -c "adapter speed 2000"   \
             -c 'targets rp2040.core0' \
             -c 'program path/to/zephyr.elf verify reset exit'

Debugging
=========

The SWD interface can also be used to debug the board. To achieve this, you can
either use SEGGER J-Link or OpenOCD.

Using SEGGER J-Link
-------------------

Use a SEGGER J-Link debug probe and follow the instructions in
:external+zephyr:ref:`Building, Flashing and Debugging <west-debugging>`.

Using OpenOCD
-------------

Install OpenOCD as described for flashing the board.

Here is an example of debugging the
:external+zephyr:zephyr:code-sample:`blinky` application:

   .. zephyr-app-commands::
      :app: zephyr/samples/basic/blinky
      :build-dir: cytron_maker_pi_rp2040
      :board: cytron_maker_pi_rp2040/rp2040
      :maybe-skip-config:
      :gen-args: \
                 -DOPENOCD=/usr/local/bin/openocd \
                 -DOPENOCD_DEFAULT_PATH=/usr/local/share/openocd/scripts \
                 -DCYTRON_RP2040_DEBUG_ADAPTER=raspberrypi-swd
      :west-args: -p
      :flash-args: -r openocd
      :goals: debug
      :host-os: unix

As with flashing, you can specify the debug adapter by specifying
:strong:`CYTRON_RP2040_DEBUG_ADAPTER` at :program:`west build` time.
There is no need to specify it at :program:`west debug` time.

You can also debug with OpenOCD and gdb launched from the command line.
Run the following command:

.. code-block:: console

   $ openocd -f interface/jlink.cfg    \
             -c 'transport select swd' \
             -f target/rp2040.cfg      \
             -c "adapter speed 2000"   \
             -c 'targets rp2040.core0'

On another terminal, run:

.. code-block:: console

   $ gdb-multiarch

Inside gdb, run:

.. code-block:: console

   (gdb) tar ext :3333
   (gdb) file path/to/zephyr.elf

You can then start debugging the board.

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

Drive a motor with USB-CDC/ACM Console
======================================

.. include:: servo.rsti

Display Test and Demonstration
==============================

.. include:: display.rsti

References
**********

.. target-notes::
