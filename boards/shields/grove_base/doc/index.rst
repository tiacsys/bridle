.. image:: /images/seeed_grove.png
   :align: right

.. _grove_base_shield_rig:

Grove Base Shields for Rigs
###########################

A Grove base shield adds `Grove System`_ connectors to a board with an Arduino,
a Raspberry Pi Pico or a Seeed Studio XIAO header. The shields on this page are
used in a :ref:`rig <rigs4zephyr>`: they add typed Grove :term:`socket`\ s for the
Grove modules that support rigs. The hardware is described on these pages:

* :ref:`grove_base_shield_v2` (V2.0 and V2.1)
* :ref:`grove_base_shield_v13`
* :ref:`grove_base_shield_v12`
* :ref:`grove_rpipico_shield_v1`
* :ref:`grove_base_shield_xiao_v1`

Utilization
***********

Requirements
============

The shields need a board with a typed Arduino, Pico or XIAO socket.
:ref:`rigs4zephyr_reference_boards` lists the boards.

Arduino header
--------------

.. list-table::
   :align: center
   :header-rows: 1

   * - Socket
     - SIG0
     - SIG1
     - Functions
     - ``grove_base_v2``
     - ``grove_base_v1``
   * - ``grove_i2c_1`` to ``grove_i2c_4``
     - SCL
     - SDA
     - GPIO, I2C
     - all four
     - V1.2: only 1 and 2
   * - ``grove_uart``
     - D0 (RX)
     - D1 (TX)
     - GPIO, UART
     - yes
     - yes
   * - ``grove_a0`` to ``grove_a3``
     - A0 to A3
     - A1 to A4
     - GPIO, ADC
     - yes
     - yes
   * - ``grove_a4``
     - A4
     - A5
     - GPIO, ADC
     - –
     - only V1.2
   * - ``grove_d1``
     - D1
     - D2
     - GPIO, PWM
     - –
     - only V1.2
   * - ``grove_d2`` to ``grove_d8``
     - D2 to D8
     - D3 to D9
     - GPIO, PWM
     - yes
     - yes
   * - ``grove_d9`` to ``grove_d12``
     - D9 to D12
     - D10 to D13
     - GPIO, PWM
     - –
     - only V1.2
   * - ``grove_d13``
     - D13
     - not connected
     - GPIO, PWM
     - –
     - only V1.2

Neighboring sockets share a pin. For example, D3 is SIG1 of ``grove_d2`` and SIG0
of ``grove_d3``. Make sure that no two modules use the same pin. ``rigc`` refuses
this if one of them uses the pin for PWM or ADC, but accepts two buttons, or a
button and an LED.

PWM, ADC, I2C and UART also need the support of the board. If the board does not
offer the function on a pin, only a module that uses it there is refused. The
:ref:`nucleo_f401re_board-extensions` has ADC only on A0, and no PWM. The base
shields also cannot pass on the PWM of a board with ``#pwm-cells = <2>``, such as
one with a SAMD21.

.. admonition:: I2C on the Base Shield V1.2 and V1.3
   :class: warning

   These shields have I2C on the pins A4 (SDA) and A5 (SCL), and not on the
   separate pins SDA and SCL. The I2C sockets only work if the board connects
   A4 and A5 to the same I2C bus. ``rigc`` does not check this. On the
   :ref:`nucleo_f401re_board-extensions`, they are different pins by default.
   There is also no warning if another module uses A4 or A5 as GPIO while I2C is
   in use.

The SPI connector of the V1.2 is not supported.

Raspberry Pi Pico header
------------------------

.. list-table::
   :align: center
   :header-rows: 1

   * - Socket of ``grove_base_rpipico_v1``
     - SIG0
     - SIG1
     - Functions
   * - ``grove_uart0``
     - GP1 (RX)
     - GP0 (TX)
     - GPIO, PWM, UART
   * - ``grove_uart1``
     - GP5 (RX)
     - GP4 (TX)
     - GPIO, PWM, UART
   * - ``grove_i2c0``
     - GP9 (SCL)
     - GP8 (SDA)
     - GPIO, PWM, I2C
   * - ``grove_i2c1``
     - GP7 (SCL)
     - GP6 (SDA)
     - GPIO, PWM, I2C
   * - ``grove_d16``
     - GP16
     - GP17
     - GPIO, PWM
   * - ``grove_d18``
     - GP18
     - GP19
     - GPIO, PWM
   * - ``grove_d20``
     - GP20
     - GP21
     - GPIO, PWM
   * - ``grove_a0``
     - GP26
     - not connected
     - GPIO, ADC
   * - ``grove_a1``
     - GP27
     - GP26
     - GPIO, ADC
   * - ``grove_a2``
     - GP28
     - GP27
     - GPIO, ADC

The analog sockets share GP26 and GP27. The SPI connector is not supported.
``grove_uart0`` is on the default console of the board. The board also enables
controllers on some pins of ``grove_uart1``, ``grove_d16`` and ``grove_d18``, see
:ref:`rpi_pico_pico_socket` before you use PWM there.

.. admonition:: UART1 and I2C0 on the Raspberry Pi Pico
   :class: note

   The :ref:`rpi_pico_board-extensions` has I2C0 on GP4 and GP5 by default, the
   pins of ``grove_uart1``. A module that uses I2C in ``grove_i2c0`` moves I2C0
   away from there. Without such a module, disable ``&i2c0`` in an overlay if you
   use UART in ``grove_uart1``. ``rigc`` warns about this.

Seeed Studio XIAO header
------------------------

.. list-table::
   :align: center
   :header-rows: 1

   * - Socket of ``grove_base_xiao_v1``
     - SIG0
     - SIG1
     - Functions
   * - ``grove_d0``
     - D0
     - D1
     - GPIO, PWM, ADC
   * - ``grove_d1``
     - D1
     - D2
     - GPIO, PWM, ADC
   * - ``grove_d2``
     - D2
     - D3
     - GPIO, PWM, ADC
   * - ``grove_uart``
     - D7 (RX)
     - D6 (TX)
     - GPIO, PWM, ADC, UART
   * - ``grove_i2c_1`` and ``grove_i2c_2``
     - D5 (SCL)
     - D4 (SDA)
     - GPIO, PWM, ADC, I2C
   * - ``grove_d8``
     - D8
     - D9
     - GPIO, PWM, ADC
   * - ``grove_d9``
     - D9
     - D10
     - GPIO, PWM, ADC

Neighboring sockets share a pin, as on the Arduino header. The two I2C sockets are
wired in parallel.

It depends on the board which pins have PWM and ADC. The :ref:`xiao_samd21` has ADC
only on D1 and D2, and no PWM. ``grove_uart`` is on its default console. Buttons in
``grove_uart`` and the I2C sockets can need polling, see
:ref:`xiao_samd21_xiao_socket`. The pads for an SPI flash on the bottom side are
not supported.

Programming
===========

.. rubric:: One module, without a rig file

Name the base shield first, and then the module with its socket. For example, a
temperature sensor on the first I2C connector:

.. zephyr-app-commands::
   :app: zephyr/samples/sensor/bme280
   :build-dir: bme280-grove_base_v2
   :board: nucleo_f401re/stm32f401xe/bbe
   :gen-args: "-DRIG=grove_base_v2;grove_bme280:socket=grove_base_v2.grove_i2c_1"
   :west-args: -p
   :goals: flash
   :compact:

.. rubric:: Several modules

In a rig file, the base shield is an instance like the modules. Their sockets
start with the name of this instance:

.. code-block:: yaml

   instances:
     - name: base
       shield: grove_base_v2
     - name: sensor
       shield: grove_bme280
       socket: base.grove_i2c_1
     - name: start
       shield: grove_btn
       socket: base.grove_d4
       params:
         gb_key:
           zephyr,code: INPUT_KEY_0

References
**********

.. target-notes::
