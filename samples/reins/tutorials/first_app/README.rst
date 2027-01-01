.. _reins-first-app-sample:

Reins tutorial: first app
#########################

Show the name of an app on the display.

Overview
********

The app ``bake`` has one page with a label.
App and page are in one file of about 30 lines.

The lesson :ref:`reins_first_app` explains the code step by step.

Requirements
************

A PC with SDL2, see :ref:`snippet-reins-sim`.

Building and Running
********************

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/tutorials/first_app
