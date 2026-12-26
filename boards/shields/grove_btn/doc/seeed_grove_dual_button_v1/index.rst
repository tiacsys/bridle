.. image:: /images/seeed_grove.png
   :align: right

.. _grove_dual_button_v1:

Grove Dual Button V1.0
######################

Overview
********

**Model:** 111020103 (r/g/b/w)

The `Grove Dual Button V1.0`_ has two buttons, each with its own signal line.
Both buttons are active low, and a pull-up resistor keeps the signals HIGH
while the buttons are released.

.. figure:: seeed_grove_dual_button_v1.jpg
   :align: center
   :alt: SEEED_GROVE_DUAL_BUTTON

Pinout Diagram
==============

The pinout of the Grove Dual Button follows the `Grove Digital Layout`_.

+-----+----------+----------------+--------+--------+
| Pin | Function | Meaning        | Shield | Board  |
+=====+==========+================+========+========+
|  1  | Dn       | Digital Signal | Output | Input  |
+-----+----------+----------------+--------+--------+
|  2  | Dn+1     | Digital Signal | Output | Input  |
+-----+----------+----------------+--------+--------+
|  3  | VCC      | 3.3V or 5V     | Input  | Output |
+-----+----------+----------------+--------+--------+
|  4  | GND      | Ground         |        |        |
+-----+----------+----------------+--------+--------+

Hardware
========

Each button outputs a LOW signal (Dn or Dn+1) when pressed,
and HIGH when released.

- `Grove Dual Button V1.0 Eagle Files, Schematic and Layout`_
- `Grove Dual Button V1.0 Schematic`_

References
**********

.. target-notes::
