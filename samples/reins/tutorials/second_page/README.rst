.. _reins-second-page-sample:

Reins tutorial: second page
###########################

Set a temperature and a baking time on two pages.

Overview
********

Both values are in the :term:`app state`, so they survive a page change.
Each page has a file of its own, and a third file contains what they share.

The folder :file:`stories` contains a test that operates the app like a user, see :ref:`reins_test_workflow`.

The lesson :ref:`reins_second_page` explains the code step by step.

Requirements
************

A PC with SDL2, see :ref:`snippet-reins-sim`.

Building and Running
********************

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/tutorials/second_page
