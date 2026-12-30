.. _nucleo_f401re_board-extensions:

Nucleo F401RE (BBE)
###################

Overview
********

This is a set of Bridle's board extensions (BBE) to the original Zephyr
upstream board |zephyr:board:nucleo_f401re| with some adaptions and
improvement on Twister and Devicetree level.

List of extensions
******************

.. rubric:: Board YAML

- add the missing features that this board supports and
  that Twister tests might depends on:

  - :code:`arduino_serial`

.. rubric:: Devicetree

- set default entries for ``model`` and ``compatible`` of the boards:

  .. list-table::
     :align: left
     :width: 50%
     :widths: 100

     * - .. rubric:: ST Nucleo F401RE

     * - .. literalinclude:: ../nucleo_f401re_bbe.dts
            :caption: nucleo_f401re_bbe.dts
            :language: DTS
            :encoding: ISO-8859-1
            :prepend: / {
            :start-at: model
            :end-at: compatible
            :append: };

- add the missing Arduino UNO R3 specific interface labels:

  - :dts:`arduino_serial: &usart2 {};`

- add a typed Arduino socket for :ref:`rigs <rigs4zephyr>`, see
  :ref:`nucleo_f401re_arduino_socket`

.. note::

   On |zephyr:board:nucleo_f401re| pin D0 (RX) and D1 (TX) are connected to
   the on-board ST-LINK/V2 and not to the Arduino header. To use them on the
   header, close the solder bridges SB62 and SB63, and open SB13 (RX) and SB14
   (TX). For more details, see schematic MB1136-C05 on sheet 4 and manual
   UM1724 section 6.8 on page 25 and table 10 on page 27.

.. _nucleo_f401re_arduino_socket:

Arduino Socket
**************

For :ref:`rigs <rigs4zephyr>`, the Arduino header is the typed socket
``arduino_r3``. Several shields can be stacked on it. The first shield with a
free choice of its SPI chip select gets D10, the next ones D9 and D8.

The socket has no PWM, and ADC only on A0: ``rigc`` cannot set up more pins for
these controllers on a board with an STM32.

.. list-table::
   :align: center
   :header-rows: 1

   * - Position
     - Pin
     - Functions
   * - A0
     - PA0
     - GPIO, ADC (ADC1 channel 0)
   * - A1
     - PA1
     - GPIO
   * - A2
     - PA4
     - GPIO
   * - A3
     - PB0
     - GPIO
   * - A4
     - PC1
     - GPIO
   * - A5
     - PC0
     - GPIO
   * - D0
     - PA3
     - GPIO, UART RX (USART2)
   * - D1
     - PA2
     - GPIO, UART TX (USART2)
   * - D2
     - PA10
     - GPIO
   * - D3
     - PB3
     - GPIO
   * - D4
     - PB5
     - GPIO
   * - D5
     - PB4
     - GPIO
   * - D6
     - PB10
     - GPIO
   * - D7
     - PA8
     - GPIO, shared with I2C3 SCL
   * - D8
     - PA9
     - GPIO, SPI CS
   * - D9
     - PC7
     - GPIO, SPI CS
   * - D10
     - PB6
     - GPIO, SPI CS, shared with USART1 TX
   * - D11
     - PA7
     - GPIO, SPI MOSI (SPI1)
   * - D12
     - PA6
     - GPIO, SPI MISO (SPI1)
   * - D13
     - PA5
     - GPIO, SPI SCK (SPI1), user LED LD2
   * - D14
     - PB9
     - I2C SDA (I2C1)
   * - D15
     - PB8
     - I2C SCL (I2C1)

To use D0 and D1, change the solder bridges as in the note above. This cuts the
connection of USART2 to the ST-LINK, which is the default console of the board.
