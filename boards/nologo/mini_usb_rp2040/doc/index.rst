.. _mini_usb_rp2040:

Mini USB RP2040
###############

The `Mini USB RP2040`_ is a very small, low-cost and versatile Chinese board
from different manufacturers or `AliExpress webshops for Mini USB RP2040`_.
It has no SWD interface, but a USB-A plug-in connector built directly into
the PCB with a direct connection to the RP2040 on-chip USB controller. The
Raspberry Pi Pico on-chip USB bootloader makes it possible to flash without
any adapter, by drag and drop.

.. admonition:: Incorrect PCB assemblies in circulation!
   :class: error

   Feedback on AliExpress suggests that assemblies are in circulation that
   use a normal two- or three-color chip LED (0606) instead of the original
   intended digital LED WS2812 (NeoPixel). Without the required series
   resistor, a chip LED is operating out of specification with far too
   much electrical current. However, the schematic and PCB layout do not
   provide any place for a series resistor to the digital LED, so it cannot
   be added later either. This poses a long-term risk of irreversible damage
   to either the incorrectly fitted chip LED or the output pad in the RP2040.

   **This will cause damage during continuous operation and the device
   should never be used unattended!**

   In such cases, **the incorrectly equipped chip LED must be throttled**
   as quickly as possible after a reset or restart by the firmware via the
   on-chip PWM unit. Please make sure to use the special board revision
   ``mini_usb_rp2040@chipled`` for this purpose and never the standard
   revisions ``mini_usb_rp2040@4mb`` or ``mini_usb_rp2040@16mb``. This
   special board revision (``@chipled``) automatically sets the duty cycle
   to 0% on the preconfigured PWM channel before the application code is
   started. **The user must avoid outputting 100% themselves.** There is
   no further protection against overload due to excessive electrical
   current. **Any duty cycle above 10% should be avoided!**

   **Please note that the special board revision (**\ ``@chipled``\ **)
   is only designed for boards with 4㎆ QSPI Flash memory (and with the
   incorrectly equipped chip LED)!**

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
to see the possible routings for each peripheral. The default assignment
is shown below.

.. include:: pinouts.rsti

Default Zephyr Peripheral Mapping:
----------------------------------

.. include:: pinmap.rsti

Supported Features
******************

The |Mini USB RP2040| board configuration supports the following hardware
features:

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
   * - WS2812 (PIO)
     - :kconfig:option:`CONFIG_LED_STRIP`
     - :dtcompatible:`worldsemi,ws2812-rpi-pico-pio`
     - N/A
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

* :bridle_file:`boards/nologo/mini_usb_rp2040/mini_usb_rp2040_defconfig`

.. zephyr-keep-sorted-stop

Board Configurations
====================

The |Mini USB RP2040| board offers an assembly option with 16㎆ Flash,
which is mapped as a hardware revision.

.. rubric:: :command:`west build -b mini_usb_rp2040`

Use the native USB device port with CDC-ACM as Zephyr console and for the
shell. Set up the QSPI Flash controller to work with 4㎆. Bind GP22 to PIO0
and drive the on-board digital RGB-LED WS2812 (NeoPixel).

.. rubric:: :command:`west build -b mini_usb_rp2040@4mb`

Use the native USB device port with CDC-ACM as Zephyr console and for the
shell. Set up the QSPI Flash controller to work with 4㎆ – the same as the default
board configuration ``mini_usb_rp2040``. Bind GP22 to PIO0 and drive the
on-board digital RGB-LED WS2812 (NeoPixel).

.. rubric:: :command:`west build -b mini_usb_rp2040@16mb`

Use the native USB device port with CDC-ACM as Zephyr console and for the
shell. Set up the QSPI Flash controller to work with 16㎆. Bind GP22 to PIO0
and drive the on-board digital RGB-LED WS2812 (NeoPixel).

.. rubric:: :command:`west build -b mini_usb_rp2040@chipled`

Use the native USB device port with CDC-ACM as Zephyr console and for the
shell. Set up the QSPI Flash controller to work with 4㎆. Bind GP22 to PWM6 (3A)
and drive the incorrectly equipped on-board chip LED; 0% duty cycle on boot.

Connections and IOs
===================

Both the Chinese website about the `Mini USB RP2040`_ and almost all AliExpress
retailers provide little information about the board connections. Some of the
data they give is pretty sketchy, especially those provided by retailers, which
keep things to the bare minimum and often mess it up. The content provided here
is the result of extensive technical evaluation, correction, rectification, and
supplementation of this publicly available information.

.. _mini_usb_rp2040_grove_if:

Laced Grove Signal Interface
----------------------------

The |Mini USB RP2040| offers the option of connecting hardware modules via a
single Qwiic/STEMMA QT connector (see |Grove connectors|). This is provided by a specific
interface for general signal mapping, the |Laced Grove Signal Interface|.

The following mappings are available:

.. zephyr-keep-sorted-start re(^\* \|\w)

* ``grove_gpios``: GPIO mapping
* ``grove_pwms``: PWM mapping

.. zephyr-keep-sorted-stop

.. tabs::

   .. zephyr-keep-sorted-start re(^\s{3}\.\. group-tab:: \w)

   .. group-tab:: GPIO mapping ``grove_gpios``

      This is the **GPIO signal line mapping** from the `RP2040 SoC`_ to the
      set of |Grove connectors| provided as |Laced Grove Signal Interface|.

      **This list may not be stable!**

      .. include:: grove_gpios.rsti

   .. group-tab:: PWM mapping ``grove_pwms``

      The corresponding mapping is always board- or SoC-specific. In addition
      to the **PWM signal line mapping**, the valid references to the PWM
      function units in the SoC or on the board are therefore also defined
      as **Grove PWM Labels**. The following table reflects the currently
      supported mapping for :code:`mini_usb_rp2040`, but this list will
      grow with further development and maintenance.

      **This list may not be complete or stable!**

      .. include:: grove_pwms.rsti

   .. zephyr-keep-sorted-stop

.. _mini_usb_rp2040_grove_sockets:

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
   * - ``grove_d17``
     - Maker Port
     - GP17 (SCL)
     - GP16 (SDA)
     - GPIO, PWM (PWM0), I2C (I2C0)

The socket can also be addressed by its bus, as ``grove_i2c_socket``.

Both PWM signals have the same period, because they come from the same PWM slice.

For example, to build for a Grove LED on ``grove_d17``:

.. zephyr-app-commands::
   :app: zephyr/samples/hello_world
   :build-dir: mini_usb_rp2040
   :board: mini_usb_rp2040/rp2040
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
8 PWM function units, each with 2 channels, besides a dedicated Timer unit. On
the |Mini USB RP2040|, almost all 16 PWM channels are available on the edge
connectors, although some channels are occupied by special signals if their
function is enabled.

ADC/TS Ports
============

The `RP2040 <RP2040 SoC_>`_ MCU has 1 ADC with 4 channels and an additional
fifth channel for the on-chip temperature sensor (TS). The ADC channels 0-3
are available on the edge connectors.

The external voltage reference ADC_VREF is directly connected to the 3.3V
power supply.

SPI Port
========

The `RP2040 <RP2040 SoC_>`_ MCU has 2 SPIs. The serial bus SPI0 is connected to
external devices over GP7 (MOSI), GP4 (MISO), GP6 (SCK), and GP5 (CSn) on the
edge connectors. SPI1 is not available in any default setup.

I2C Port
========

The `RP2040 <RP2040 SoC_>`_ MCU has 2 I2Cs. The serial buses I2C0 and I2C1 are
connected to external devices by default over GP16 (I2C0_SDA) and GP17 (I2C0_SCL)
on the Grove compatible Qwiic/STEMMA QT connector, and GP14 (I2C1_SDA) and
GP15 (I2C1_SCL) on the edge connectors. I2C1 is available but disabled in
any default setup.

Serial Port
===========

The `RP2040 <RP2040 SoC_>`_ MCU has 2 UARTs. One of the UARTs (UART0) is
connected to external devices over GP0 (TX) and GP1 (RX) on the edge
connectors. Optionally, the hardware handshake signals GP2 (CTS) and GP3 (RTS)
can be used for flow control.

USB Device Port
===============

The `RP2040 <RP2040 SoC_>`_ MCU has a (native) USB device port that can be used
to communicate with a host PC. See the
:external+zephyr:zephyr:code-sample-category:`usb` sample applications for more,
such as the :external+zephyr:zephyr:code-sample:`usb-cdc-acm` sample, which sets
up a virtual serial port that echoes characters back to the host PC. The
|Mini USB RP2040| provides the Zephyr console by default on the USB port
as :external+zephyr:ref:`usb_device_cdc_acm`:

   .. container:: highlight-console notranslate literal-block

      .. parsed-literal::

         USB device idVendor=\ |mini_usb_rp2040_VID|, idProduct=\ |mini_usb_rp2040_PID_CON|, bcdDevice=\ |mini_usb_rp2040_BCD_CON|
         USB device strings: Mfr=1, Product=2, SerialNumber=3
         Product: |mini_usb_rp2040_PStr_CON|
         Manufacturer: |mini_usb_rp2040_VStr|
         SerialNumber: B163A72F0CF0C97A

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

Sample: SPI via PIO
===================

The :zephyr_file:`samples/sensor/bme280/README.rst` sample includes a
demonstration of using the PIO SPI driver to communicate with an
environmental sensor. The PIO SPI driver supports using any
combination of GPIO pins for an SPI bus, as well as allowing up to
four independent SPI buses on a single board (using the two SPI
devices as well as both PIO devices).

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

.. include:: led_strip.rsti

Hello Shell on the USB Console (CDC/ACM)
========================================

.. include:: helloshell.rsti

More Samples
************

.. rubric:: Grove Module Samples

All currently supported Grove modules can be reused on the Qwiic / STEMMA QT
connector using a conversion cable. Only the corresponding :ref:`rig <rigs4zephyr>`
needs to be specified.

Hello Shell with sensor access to Grove BMP280
==============================================

.. include:: helloshell_grove.rsti

BME280 humidity and pressure sensor with Grove BMP280
=====================================================

.. include:: bme280_grove.rsti

LED Blinky with Grove LED Button (Qwiic signals as GPIO)
========================================================

.. include:: blinky_grove.rsti

LED Fade with a Grove LED (Qwiic signals as PWM)
================================================

.. include:: fade_grove.rsti

LED Switch with Grove LED Button (Qwiic signals as GPIO)
========================================================

.. include:: button_grove.rsti

References
**********

.. target-notes::

.. |LED Shields| replace:: :ref:`grove_led_shield`
.. |Button Shields| replace:: :ref:`grove_button_shield`
.. |Sensor Shields| replace:: :ref:`grove_sensor_shield`
