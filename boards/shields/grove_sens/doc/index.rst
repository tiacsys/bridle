.. image:: /images/seeed_grove.png
   :align: right

.. _grove_sensor_shield:

Grove Sensor Shields
####################

Bridle supports a couple of different Sensor shields carrying Seeed Studio
`Grove System`_ connectors. Please download and read through the
`Preface - Getting Started`_ and `Introduction to Grove`_ before
use the product. Also have a look on the SiPEED Wiki page about the
`Grove standard interfaces`_.

Seeed Studio Sensor Shields
***************************

Variants and Versions
=====================

Here find the comparison between various variants and versions of Seeed Studio
Sensor Shields:

+--------------------------+----------------+----------------+----------------------+
| Parameter                | BME280 V1.0    | BMP280 V1.0    | DPS310 V1.0          |
+==========================+================+================+======================+
| Release Date             | Mar 2016       | Mar 2016       | Aug 2019             |
+--------------------------+----------------+----------------+----------------------+
| Operation Voltage        | 3.3V or 5V     | 3.3V or 5V     | 3.3V or 5V           |
+--------------------------+----------------+----------------+----------------------+
| Temperature Range        | -40℃ to +85℃   | -40℃ to +85℃   | -40℃ to +85℃         |
+--------------------------+----------------+----------------+----------------------+
| Humidity Range           | 0 to 100%      | –––––––––––––– | –––––––––––––––––––– |
+--------------------------+----------------+----------------+----------------------+
| Pressure Range           | 300 to 1100 ㍱ | 300 to 1100 ㍱ | 300 to 1200 ㍱       |
+--------------------------+----------------+----------------+----------------------+
| Pressure Precision       | –––––––––––––– | –––––––––––––– | ± 0.002 ㍱ / ±0.02 m |
+--------------------------+----------------+----------------+----------------------+
| Pressure Accuracy (abs.) | ± 1 ㍱ / ±8 m  | ± 1 ㍱ / ±8 m  | ± 1 ㍱ / ±8 m        |
+--------------------------+----------------+----------------+----------------------+
| Pressure Accuracy (rel.) | ± 0.12 ㍱      | ± 0.12 ㍱      | ± 0.06 ㍱ / ±0.5 m   |
+--------------------------+----------------+----------------+----------------------+
| Pressure Resolution      | 0.18 ㎩        | 0.18 ㎩        | 0.06 ㎩              |
+--------------------------+----------------+----------------+----------------------+
| Grove Connectors         | 1              | 1              | 1                    |
+--------------------------+----------------+----------------+----------------------+
| Digital Ports            |                |                |                      |
+--------------------------+----------------+----------------+----------------------+
| Analog Ports             |                |                |                      |
+--------------------------+----------------+----------------+----------------------+
| UART Ports               |                |                |                      |
+--------------------------+----------------+----------------+----------------------+
| I2C Ports                | 1 (Grove)      | 1 (Grove)      | 1 (Grove)            |
+--------------------------+----------------+----------------+----------------------+
| SPI Ports                | 1              | 1              | 1                    |
+--------------------------+----------------+----------------+----------------------+

.. toctree::
   :caption: Supported Grove Sensor Shields
   :maxdepth: 1
   :glob:

   **/index

Utilization
***********

Requirements
============

The shields are used in a :ref:`rig <rigs4zephyr>`. They need a board with a
typed Grove :term:`socket` that offers I2C. :ref:`rigs4zephyr_reference_boards`
lists the boards.

.. list-table::
   :align: center
   :header-rows: 1

   * - Module
     - Shield
     - I2C address
     - Other address
     - Setting
   * - :ref:`grove_sens_bme280_v1`
     - ``grove_bme280``
     - ``0x76``
     - ``0x77``
     - ``gbme_addr``
   * - :ref:`grove_sens_bmp280_v1`
     - ``grove_bmp280``
     - ``0x77``
     - ``0x76``
     - ``gbmp_addr``
   * - :ref:`grove_sens_dps310_v1`
     - ``grove_dps310``
     - ``0x77``
     - ``0x76``
     - ``gdps_addr``

The module has the first address when you buy it. A solder bridge on the module
changes it to the other one.

Programming
===========

.. rubric:: One sensor, without a rig file

Name the shield and the socket when you invoke ``west build``. For example, on
the socket ``grove_i2c_socket_1`` of the :ref:`seeeduino_lotus`:

.. zephyr-app-commands::
   :app: zephyr/samples/sensor/bme280
   :build-dir: bme280-grove_bme280
   :board: seeeduino_lotus
   :gen-args: -DRIG=grove_bme280:socket=grove_i2c_socket_1
   :west-args: -p
   :goals: flash
   :compact:

The sample shows the measured values once per second. It also works with
``grove_bmp280``, which uses the same driver, but has no humidity sensor.

.. rubric:: Another I2C address

If you changed the solder bridge, name the address with the setting from the
table above:

.. zephyr-app-commands::
   :app: zephyr/samples/sensor/bme280
   :build-dir: bme280-grove_bme280
   :board: seeeduino_lotus
   :gen-args: -DRIG=grove_bme280:socket=grove_i2c_socket_1:config.gbme_addr=0x77
   :west-args: -p
   :goals: flash
   :compact:

.. rubric:: Several sensors

Two sensors on the same I2C bus need different addresses. If you do not name
them, ``rigc`` chooses them. For example, the BMP280 and the DPS310 both have the
address ``0x77``. This puts them on the two I2C sockets of the
:ref:`seeeduino_lotus`:

.. zephyr-app-commands::
   :app: zephyr/samples/sensor/sensor_shell
   :build-dir: sensor_shell-grove_sens
   :board: seeeduino_lotus
   :gen-args: "-DRIG=grove_bmp280:socket=grove_i2c_socket_1;grove_dps310:socket=grove_i2c_socket_2"
   :west-args: -p
   :goals: flash
   :compact:

The file :file:`rig/config-sheet.md` in the build folder then says how to set the
solder bridges:

.. code-block:: none

   - grove_bmp280 (grove_i2c_socket_1): set I2C address solder bridge to state 0 → device address 0x77
   - grove_dps310 (grove_i2c_socket_2): set I2C address solder bridge to state 1 → device address 0x76

State 0 is how the module is delivered. So only the DPS310 has to be changed.
Then read both sensors in the shell:

.. code-block:: console

   uart:~$ sensor get sensor@77
   uart:~$ sensor get sensor@76

In a rig file, the address belongs to the instance:

.. code-block:: yaml

   instances:
     - name: indoor
       shield: grove_bmp280
       socket: grove_i2c_socket_1
     - name: outdoor
       shield: grove_dps310
       socket: grove_i2c_socket_2
       config:
         gdps_addr: 0x76

References
**********

.. target-notes::
