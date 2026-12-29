.. _reins-draw-page-sample:

Reins tutorial: draw a page
###########################

Change a temperature with two buttons.

Overview
********

The page remembers the temperature and its label in the :term:`page state`.
The temperature is only a number on the display, nothing heats up.

The lesson :ref:`reins_draw_page` explains the code step by step.

Requirements
************

A PC with SDL2, see :ref:`snippet-reins-sim`.

Building and Running
********************

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/tutorials/draw_page
