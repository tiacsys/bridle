.. image:: /images/seeed_grove.png
   :align: right

.. _grove_button_led_v1:

Grove LED Button V1.0
#####################

Overview
********

**Model:** 111020044 (r), 111020045 (y), 111020046 (b)

The `Grove LED Button V1.0`_ combines a yellow, blue or red LED with a
momentary tactile push button in Grove form factor. An N-channel MOSFET
controls the LED, for a high switching speed and a low current consumption.
The button is active low, and a pull-up resistor keeps the signal HIGH while
the button is released.

.. figure:: seeed_grove_led_button_v1.jpg
   :align: center
   :alt: SEEED_GROVE_LED_BUTTON

Pinout Diagram
==============

The pinout of the Grove LED Button follows the `Grove Digital Layout`_.

+-----+----------+----------------+--------+--------+
| Pin | Function | Meaning        | Shield | Board  |
+=====+==========+================+========+========+
|  1  | Dn       | Digital Signal | Input  | Output |
+-----+----------+----------------+--------+--------+
|  2  | Dn+1     | Digital Signal | Output | Input  |
+-----+----------+----------------+--------+--------+
|  3  | VCC      | 3.3V or 5V     | Input  | Output |
+-----+----------+----------------+--------+--------+
|  4  | GND      | Ground         |        |        |
+-----+----------+----------------+--------+--------+

Hardware
========

The button outputs a LOW signal (Dn+1) when pressed, and HIGH when released.

- `Grove LED Button V1.0 Eagle Files, Schematic and Layout`_

References
**********

.. target-notes::
