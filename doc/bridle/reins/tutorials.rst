.. _reins_tutorials:

Tutorials
#########

In these lessons you build a small app for an oven, step by step.
Each lesson adds one new idea to the one before, so read them in this order.

.. toctree::
   :maxdepth: 1

   first-app
   draw-page
   second-page
   live-data
   real-board

You need:

* a workspace with |BRIDLE|, see :ref:`gs_installing`
* a PC with SDL2 for the simulated display, see :ref:`snippet-reins-sim`
* the Python packages with which the build makes the icons:

  .. code-block:: console

     $ pip install --requirement bridle/zephyr/requirements-reins.txt

You should know how to build a Zephyr application.
You do not need experience with LVGL, and a board only for the last lesson.

The finished code of each lesson is a sample, see :ref:`reins-tutorial-samples`.
