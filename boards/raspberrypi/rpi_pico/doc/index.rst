.. _rpi_pico_board-extensions:

Raspberry Pi Pico (BBE)
#######################

Overview
********

This is a set of Bridle's board extensions (BBE) to the original Zephyr
upstream board |zephyr:board:rpi_pico| with some adaptions and improvement
on Twister, Kconfig and Devicetree level.

List of extensions
******************

.. rubric:: Board YAML

- add the missing features that this board supports and
  that Twister tests might depends on:

  - :code:`rpipico_gpio`
  - :code:`rpipico_i2c`
  - :code:`rpipico_spi`
  - :code:`rpipico_serial`
  - :code:`usbd`

.. rubric:: Kconfig

- :brd:`deactivate` self powered USB explicitly and set the maximum of
  electrical current consumption to :brd:`500㎃`:

  - |CONFIG_CDC_ACM_SERIAL_SELF_POWERED|
  - |CONFIG_CDC_ACM_SERIAL_MAX_POWER|

  .. list-table::
     :align: left
     :width: 50%
     :widths: 100

     * - .. rubric:: Raspberry Pi Pico and Pico W

     * - .. literalinclude:: ../Kconfig.defconfig
            :caption: Kconfig.defconfig
            :language: Kconfig
            :encoding: ISO-8859-1
            :emphasize-lines: 1-2,5-6
            :start-at: config CDC_ACM_SERIAL_SELF_POWERED
            :end-before: Logger cannot use itself to log

- :brd:`change` log level only in case of use the native USB device port
  :dtcompatible:`raspberrypi,pico-usbd` with CDC-ACM UART
  :dtcompatible:`zephyr,cdc-acm-uart` as Zephyr console:

  - |CONFIG_USBD_CDC_ACM_LOG_LEVEL_CHOICE| :=
    |CONFIG_USBD_CDC_ACM_LOG_LEVEL_OFF|
  - |CONFIG_USBD_LOG_LEVEL_CHOICE| :=
    |CONFIG_USBD_LOG_LEVEL_ERR|
  - |CONFIG_UDC_DRIVER_LOG_LEVEL_CHOICE| :=
    |CONFIG_UDC_DRIVER_LOG_LEVEL_ERR|

  .. list-table::
     :align: left
     :width: 50%
     :widths: 100

     * - .. rubric:: Raspberry Pi Pico and Pico W

     * - .. literalinclude:: ../Kconfig.defconfig
            :caption: Kconfig.defconfig
            :language: Kconfig
            :encoding: ISO-8859-1
            :lines: -14,23-
            :emphasize-lines: 3-4,16-17,22-23,28-29
            :start-at: Workaround for not being able to have commas in macro arguments
            :end-at: endif # zephyr,cdc-acm-uart

.. rubric:: Devicetree

- set default entries for ``model`` and ``compatible`` of the boards:

  .. list-table::
     :align: left
     :width: 50%
     :widths: 100

     * - .. rubric:: Raspberry Pi Pico

     * - .. literalinclude:: ../rpi_pico_rp2040_bbe.dts
            :caption: rpi_pico_rp2040_bbe.dts
            :language: DTS
            :encoding: ISO-8859-1
            :prepend: / {
            :start-at: model
            :end-before: chosen {
            :append: };

  .. list-table::
     :align: left
     :width: 50%
     :widths: 100

     * - .. rubric:: Raspberry Pi Pico - MCUboot

     * - .. literalinclude:: ../rpi_pico_rp2040_mcuboot_bbe.dts
            :caption: rpi_pico_rp2040_mcuboot_bbe.dts
            :language: DTS
            :encoding: ISO-8859-1
            :prepend: / {
            :start-at: model
            :end-before: chosen {
            :append: };

  .. list-table::
     :align: left
     :width: 50%
     :widths: 100

     * - .. rubric:: Raspberry Pi Pico W

     * - .. literalinclude:: ../rpi_pico_rp2040_w_bbe.dts
            :caption: rpi_pico_rp2040_w_bbe.dts
            :language: DTS
            :encoding: ISO-8859-1
            :prepend: / {
            :start-at: model
            :end-before: chosen {
            :append: };

  .. list-table::
     :align: left
     :width: 50%
     :widths: 100

     * - .. rubric:: Raspberry Pi Pico W - MCUboot

     * - .. literalinclude:: ../rpi_pico_rp2040_w_mcuboot_bbe.dts
            :caption: rpi_pico_rp2040_w_mcuboot_bbe.dts
            :language: DTS
            :encoding: ISO-8859-1
            :prepend: / {
            :start-at: model
            :end-before: chosen {
            :append: };

- add the Bridle specific edge connecor binding
  :dtcompatible:`raspberrypi,pico-header-r3`

  .. list-table::
     :align: left
     :width: 50%
     :widths: 100

     * - .. rubric:: Raspberry Pi Pico and Pico W

     * - .. literalinclude:: ../rpipico_r3_connector.dtsi
            :caption: rpipico_r3_connector.dtsi
            :language: DTS
            :encoding: ISO-8859-1
            :prepend: / {
            :start-at: rpipico_header: pico-connector-r3 {
            :end-at: };
            :append: };

- add the Bridle specific interface labels:

  - :dts:`rpipico_serial: &pico_serial {};`
  - :dts:`rpipico_spi: &pico_spi {};`
  - :dts:`rpipico_spi0: &pico_spi0 {};`
  - :dts:`rpipico_spi1: &pico_spi1 {};`
  - :dts:`rpipico_i2c: &pico_i2c {};`
  - :dts:`rpipico_i2c0: &pico_i2c0 {};`
  - :dts:`rpipico_i2c1: &pico_i2c1 {};`

- enable the RP2040 SoC reset controller bindet as
  :dtcompatible:`raspberrypi,pico-reset`

  .. list-table::
     :align: left
     :width: 50%
     :widths: 100

     * - .. rubric:: Raspberry Pi Pico and Pico W

     * - .. literalinclude:: ../rpipico_r3.dtsi
            :caption: rpipico_r3.dtsi
            :language: DTS
            :encoding: ISO-8859-1
            :start-at: &reset {
            :end-at: };

- prepare the RP2040 SoC SPI1 controller bindet as
  :dtcompatible:`raspberrypi,pico-spi` with default
  :dtcompatible:`raspberrypi,pico-pinctrl` and
  :dts:`clock-frequency = <DT_FREQ_M(8)>;`
  properties, but explicitly set this to disabled status

  .. list-table::
     :align: left
     :width: 50%
     :widths: 100

     * - .. rubric:: Raspberry Pi Pico and Pico W

     * - .. literalinclude:: ../rpipico_r3-spi1.dtsi
            :caption: rpipico_r3-spi1.dtsi
            :language: DTS
            :encoding: ISO-8859-1
            :start-at: &spi1 {
            :end-at: };

         .. literalinclude:: ../rpipico_r3-pinctrl.dtsi
            :caption: rpipico_r3-pinctrl.dtsi
            :language: DTS
            :encoding: ISO-8859-1
            :prepend: &pinctrl {
            :start-at: spi1_default: spi1_default {
            :end-before: }; // pinctrl
            :append: };

- add a typed socket for :ref:`rigs <rigs4zephyr>`, see
  :ref:`rpi_pico_pico_socket`

.. _rpi_pico_pico_socket:

Pico Socket
***********

For :ref:`rigs <rigs4zephyr>`, the header is the typed socket ``rpipico_r3``.
Several shields can be stacked on it. All variants on this page have it.

.. list-table::
   :align: center
   :header-rows: 1

   * - Position
     - Pin
     - Functions
   * - D0
     - GP0
     - GPIO, PWM0 A, UART TX (UART0)
   * - D1
     - GP1
     - GPIO, PWM0 B, UART RX (UART0)
   * - D2
     - GP2
     - GPIO, PWM1 A
   * - D3
     - GP3
     - GPIO, PWM1 B
   * - D4
     - GP4
     - GPIO, PWM2 A, I2C SDA (I2C0), UART TX (UART1)
   * - D5
     - GP5
     - GPIO, PWM2 B, I2C SCL (I2C0), UART RX (UART1)
   * - D6
     - GP6
     - GPIO, PWM3 A, I2C SDA (I2C1)
   * - D7
     - GP7
     - GPIO, PWM3 B, I2C SCL (I2C1)
   * - D8
     - GP8
     - GPIO, PWM4 A, I2C SDA (I2C0)
   * - D9
     - GP9
     - GPIO, PWM4 B, I2C SCL (I2C0)
   * - D10
     - GP10
     - GPIO, PWM5 A
   * - D11
     - GP11
     - GPIO, PWM5 B
   * - D12
     - GP12
     - GPIO, PWM6 A
   * - D13
     - GP13
     - GPIO, PWM6 B
   * - D14
     - GP14
     - GPIO, PWM7 A
   * - D15
     - GP15
     - GPIO, PWM7 B
   * - D16
     - GP16
     - GPIO, PWM0 A, SPI RX (SPI0)
   * - D17
     - GP17
     - GPIO, PWM0 B, SPI CSn (SPI0)
   * - D18
     - GP18
     - GPIO, PWM1 A, SPI SCK (SPI0)
   * - D19
     - GP19
     - GPIO, PWM1 B, SPI TX (SPI0)
   * - D20
     - GP20
     - GPIO, PWM2 A
   * - D21
     - GP21
     - GPIO, PWM2 B
   * - D22
     - GP22
     - GPIO, PWM3 A
   * - A0
     - GP26
     - GPIO, PWM5 A, ADC channel 0
   * - A1
     - GP27
     - GPIO, PWM5 B, ADC channel 1
   * - A2
     - GP28
     - GPIO, PWM6 A, ADC channel 2

I2C0 is on GP4 and GP5 by default. If a rig uses it on GP8 and GP9, ``rigc``
moves it there. It cannot be on both. UART1 is off by default, and ``rigc``
enables it for a rig that uses it. If I2C0 then stays on GP4 and GP5, disable
I2C0 in an overlay. ``rigc`` warns about this.

Two pins with the same PWM channel, like GP0 and GP16, cannot be used for PWM at
the same time. ``rigc`` refuses this.

The two channels of a slice, like PWM2 A and B, have the same period.

The board enables SPI0 on GP16 to GP19 and I2C0 on GP4 and GP5. A build with
``CONFIG_SPI`` or ``CONFIG_I2C`` also starts these controllers. If a rig has PWM on
the same pins, only one of the two gets them, and ``rigc`` does not warn. Disable
the controller in an overlay.

GP0 and GP1 are the default console of the board. A module there needs another
console, or none.
