.. _reins_live_data:

Show live data
##############

**A service does the work, and the page only watches it.**
In this lesson, the oven really heats up, and the main page shows its temperature.

.. admonition:: Prerequisites

   The app from :ref:`reins_second_page`.

.. warning::

   The heater is a simulation.
   Do not use this code to control a real one.

Write the heater
****************

An oven has to stay hot whatever the display shows.
So the heater is not a part of the app, but a :term:`service` in a file of its own.
It tells everybody else about the temperature with a message on a ``zbus`` channel.

Create the file :file:`src/heater.h` with the message, the channel and two functions:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/heater.h
   :language: c
   :start-at: #ifndef HEATER_H_

The file :file:`src/heater.c` begins with the channel and its first value:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/heater.c
   :language: c
   :start-at: #include <zephyr/init.h>
   :end-before: static atomic_t target

The target temperature moves from the app into the service, because the heater needs it all the time:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/heater.c
   :language: c
   :start-at: static atomic_t target
   :end-before: static void step_handler

Twice per second, the temperature gets a bit closer to the target, and the heater publishes it:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/heater.c
   :language: c
   :start-at: static void step_handler
   :end-before: static int heater_init

At the end, ``SYS_INIT()`` starts the service with the device:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/heater.c
   :language: c
   :start-at: static int heater_init

Nothing in this file has to do with Reins.

Add it to the build
*******************

Name the new file in :file:`CMakeLists.txt`:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/CMakeLists.txt
   :language: cmake
   :start-at: target_sources

Enable ``zbus`` in :file:`prj.conf`:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/prj.conf
   :language: cfg
   :start-at: CONFIG_ZBUS
   :end-at: CONFIG_ZBUS

Use the target of the heater
****************************

The rest of this lesson is about :file:`src/bake.c`.
It needs three more header files:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/bake.c
   :language: c
   :start-at: #include <errno.h>
   :end-before: LOG_MODULE_REGISTER

The :term:`app state` now only contains the baking time.
Remove ``target`` from it, and ``DEFAULT_TARGET`` as well.
The main page gets a second label, because it shows two temperatures from now on:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/bake.c
   :language: c
   :start-at: /* App state
   :end-before: struct time_page

So ``get_bake()`` only has to set the default of the baking time:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/bake.c
   :language: c
   :start-at: static struct bake *get_bake
   :end-before: static lv_obj_t *add_value

The buttons change the target of the heater:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/bake.c
   :language: c
   :start-at: static void show_target
   :end-before: static void colder

In ``main_open()``, the new label shows the target.
The temperature is not known yet, so its label starts with ``--``:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/bake.c
   :language: c
   :start-at: static int main_open
   :end-before: static int main_update

Watch the heater
****************

This function reads the message and shows the temperature:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/bake.c
   :language: c
   :start-at: static int main_update
   :end-before: static void change_minutes

You never call it yourself.
Give it to the page as ``update``, and say which channel the page watches:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/bake.c
   :language: c
   :start-at: REINS_PAGE_DEFINE(bake, main
   :end-at: REINS_PAGE_WATCH

Reins now calls ``main_update()`` when the page opens, and after each new message.
When the page closes, this stops, and you do not have to clean up anything.

Run it
******

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bake

The temperature rises by 5 °C twice per second, until it reaches the target.
Open :guilabel:`Time`, wait for a few seconds and go back.
The oven is hotter than before, because the heater went on without the page.

Next
****

You now know the most important parts of Reins.
From here, you can go on with:

* the sample :ref:`reins-oven-sample`, which has a second app with a curve of the temperature
* :ref:`reins_presentation_only`, to understand why the heater is not a part of the app
* :ref:`reins_data_updates`, for the exact rules of ``update``
* :ref:`reins_map_buttons`, to use the buttons or the knob of a real device
* :ref:`reins_apps_pages_state`, to learn more about page changes and where to keep which data
