.. _reins-live-data-sample:

Reins tutorial: live data
#########################

Watch how a simulated oven heats up.

Overview
********

The heater is a :term:`service` with a file of its own.
The main page :term:`watches <watch>` its ``zbus`` channel, and shows each new temperature.
The oven also heats up while the other page is open.

The folder :file:`stories` contains tests that operate the app like a user, see :ref:`reins_test_workflow`.

.. warning::

   The heater is a simulation.
   Do not use this code to control a real one.

The lesson :ref:`reins_live_data` explains the code step by step.

Requirements
************

A PC with SDL2, see :ref:`snippet-reins-sim`.

Building and Running
********************

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/tutorials/live_data
