.. image:: /images/seeed_grove.png
   :align: right

.. _grove_sensor_shield_legacy:

Grove Sensor Shields (deprecated)
#################################

.. admonition:: Deprecated
   :class: warning

   The shields ``grove_sens_bme280``, ``grove_sens_bmp280`` and
   ``grove_sens_dps310`` will be removed in a future release. On a board with
   typed Grove sockets, use the shields ``grove_bme280``, ``grove_bmp280`` and
   ``grove_dps310`` in a rig instead. The page :ref:`grove_sensor_shield`
   describes them, and also the supported modules.

Utilization
***********

Requirements
============

These shields can only be used with a development board or shield that provides
a configuration for `Grove System`_ connectors with `Grove I2C Layout`_
and defines the devicetree phandle ``grove_i2c``.

Programming
===========

Set ``-DSHIELD=grove_sens_X`` when you invoke ``west build``, where ``X`` is the
type of the sensor. For example:

#. :ref:`grove_base_shield_v2` on |zephyr:board:mimxrt1060_evk|
   for **Grove BME280 Sensor**:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_base_v2-grove_sens_bme280
      :board: mimxrt1060_evk@B/mimxrt1062/qspi
      :shield: "seeed_grove_base_v2 grove_sens_bme280"
      :goals: flash
      :west-args: -p
      :host-os: unix

#. :ref:`grove_base_shield_v13` or :ref:`grove_base_shield_v12` on
   |zephyr:board:mimxrt1060_evk| for **Grove BMP280 Sensor**:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_base_v1-grove_sens_bmp280
      :board: mimxrt1060_evk@B/mimxrt1062/qspi
      :shield: "seeed_grove_base_v1 grove_sens_bmp280"
      :goals: flash
      :west-args: -p
      :host-os: unix

References
**********

.. target-notes::
