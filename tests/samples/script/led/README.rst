.. _tests-samples-script-led:

Script LED sample
#################

Run the sources of the sample :ref:`script-led-sample` and check the pin of the LED.
The shell commands run on the dummy shell. On |zephyr:board:mps2|, an overlay moves
the LED to an emulated GPIO port.

Building and Running
********************

.. code-block:: console

   $ west twister -T bridle/tests/samples/script/led
