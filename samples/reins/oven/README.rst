.. _reins-oven-sample:

Oven with a display
###################

Operate a simulated oven on a small display, made with :ref:`reins`.

Overview
********

If :ref:`reins` is new to you, start with its :ref:`tutorials <reins_tutorials>`.

The app ``oven`` has two pages:

* ``oven/main`` shows the temperature, and two buttons change the target.
* ``oven/timer`` sets the baking time with a slider.
  The time is only an example for a value that both pages use, the oven does not switch off.

The sample shows how the parts of a product belong together:

* :bridle_file:`samples/reins/oven/src/heater.c` does the work.
  It does not use Reins, and it goes on heating whatever the display shows.
* :bridle_file:`samples/reins/oven/src/oven_app.c` only presents the data.
  The baking time is in the :term:`app state`, so it survives a page change.
  Pointers to widgets are in the :term:`page state`.

There is no ``main()``, because both parts start by themselves.

.. warning::

   The heater is a simulation.
   Do not use this code to control a real one.

Requirements
************

A PC with SDL2, see :ref:`snippet-reins-sim`.

Building and Running
********************

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/oven

A window opens.
Use the left mouse button as the finger on the touch panel, or the arrow keys, :kbd:`Enter` and :kbd:`Esc`.
:ref:`snippet-reins-sim` lists all keys.
Press :kbd:`Ctrl+C` in the terminal to stop.

.. rubric:: Sample Output

The log shows both sides: ``oven_app`` is what the user did, and ``heater_service`` is what the oven does with it.
Here the user presses :guilabel:`+10`, sets the baking time and goes back:

.. code-block:: none

   <inf> reins_lvgl: LVGL backend initialized, display sdl_dc, 320 x 240
   <inf> reins: Started: oven/main
   <inf> oven_app: Button +10
   <inf> heater_service: Target 190 °C
   <inf> oven_app: Button Timer
   <inf> reins: Open: oven/timer
   <inf> oven_app: Baking time 45 min
   <inf> oven_app: Button Back
   <inf> reins: Home: oven/main
   <inf> heater_service: Target reached, 190 °C
