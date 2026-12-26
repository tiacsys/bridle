.. image:: /images/seeed_grove.png
   :align: right

.. _grove_led_shield_legacy:

Grove LED Shields (deprecated)
##############################

.. admonition:: Deprecated
   :class: warning

   The shields ``grove_led_dX`` and ``grove_pwm_led_dX`` will be removed in a
   future release. On a board with typed Grove sockets, use the shields
   ``grove_led`` and ``grove_pwm_led`` in a rig instead. The page
   :ref:`grove_led_shield` describes them, and also the supported modules.

Utilization
***********

Requirements
============

These shields can only be used with a development board or shield that provides
a configuration for `Grove System`_ connectors with `Grove Digital Layout`_
and defines the devicetree phandles ``grove_gpios`` and ``grove_pwms`` as an
|Laced Grove Signal Interface|.

Programming
===========

Set ``-DSHIELD=grove_led_dX`` or ``-DSHIELD=grove_pwm_led_dX`` when you invoke
``west build``, where ``X`` is the ordinal number of a signal from the
|Laced Grove Signal Interface|. For example:

#. :ref:`grove_base_shield_v2` on |zephyr:board:mimxrt1060_evk|
   for **GPIO driven LED** on Grove ``D5``:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_base_v2-grove_led_d5
      :board: mimxrt1060_evk@B/mimxrt1062/qspi
      :shield: "seeed_grove_base_v2 grove_led_d5"
      :goals: flash
      :west-args: -p
      :host-os: unix

#. :ref:`grove_base_shield_v2` on |zephyr:board:mimxrt1060_evk|
   for **PWM driven LED** on Grove ``D5``:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_base_v2-grove_pwm_led_d5
      :board: mimxrt1060_evk@B/mimxrt1062/qspi
      :shield: "seeed_grove_base_v2 grove_pwm_led_d5"
      :goals: flash
      :west-args: -p
      :host-os: unix

#. :ref:`grove_base_shield_v13` or :ref:`grove_base_shield_v12` on
   |zephyr:board:mimxrt1060_evk| for **GPIO driven LED** on Grove ``D5``:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_base_v1-grove_led_d5
      :board: mimxrt1060_evk@B/mimxrt1062/qspi
      :shield: "seeed_grove_base_v1 grove_led_d5"
      :goals: flash
      :west-args: -p
      :host-os: unix

#. :ref:`grove_base_shield_v13` or :ref:`grove_base_shield_v12` on
   |zephyr:board:mimxrt1060_evk| for **PWM driven LED** on Grove ``D5``:

   .. zephyr-app-commands::
      :app: bridle/samples/helloshell
      :build-dir: helloshell-seeed_grove_base_v1-grove_pwm_led_d5
      :board: mimxrt1060_evk@B/mimxrt1062/qspi
      :shield: "seeed_grove_base_v1 grove_pwm_led_d5"
      :goals: flash
      :west-args: -p
      :host-os: unix

References
**********

.. target-notes::
