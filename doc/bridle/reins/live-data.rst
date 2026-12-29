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
So the heater is not a part of the app, but a :term:`service` in a folder of its own.
It tells everybody else about the temperature with a message on a ``zbus`` channel.

Create the file :file:`src/service/heater.h` with the message, the channel and two functions:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/service/heater.h
   :language: c
   :start-at: #ifndef HEATER_H_

The file :file:`src/service/heater.c` begins with the channel and its first value:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/service/heater.c
   :language: c
   :start-at: #include <zephyr/init.h>
   :end-before: static atomic_t target

The target temperature moves from the app into the service, because the heater needs it all the time.
Its limits move, too, so they hold for every part of the product that changes the target:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/service/heater.c
   :language: c
   :start-at: static atomic_t target
   :end-before: static void step_handler

Twice per second, the temperature gets a bit closer to the target, and the heater publishes it:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/service/heater.c
   :language: c
   :start-at: static void step_handler
   :end-before: static int heater_init

At the end, ``SYS_INIT()`` starts the service with the device:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/service/heater.c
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

In :file:`src/bake_app.h`, the :term:`app state` now only contains the baking time:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/bake_app.h
   :language: c
   :start-at: /* App state
   :end-before: REINS_APP_DECLARE

In :file:`src/bake_app.c`, remove ``target`` from ``bake_init()``, and the three lines with ``DEFAULT_TARGET``, ``MIN_TARGET`` and ``MAX_TARGET``.
Include ``service/heater.h``, and replace ``bake_change_target()``.
It now changes the target of the heater:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/bake_app.c
   :language: c
   :start-at: void bake_change_target
   :end-before: void bake_change_minutes

The function does not need the app state any more, so remove this parameter in :file:`src/bake_app.h`, too.

The page for the baking time stays as it is.
The rest of this lesson is about :file:`src/pages/main.c`.
Replace the beginning of the file, up to ``colder()``.
The page gets a second label, and it does not need the app state any more:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/pages/main.c
   :language: c
   :start-at: #include <errno.h>
   :end-before: static void colder

Replace ``main_open()``, too.
The new label shows the target.
The temperature is not known yet, so its label starts with ``--``:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/pages/main.c
   :language: c
   :start-at: static int main_open
   :end-before: static int main_update

Watch the heater
****************

Add a function below ``main_open()`` that reads the message and shows the temperature:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/pages/main.c
   :language: c
   :start-at: static int main_update
   :end-before: REINS_PAGE_DEFINE

You never call it yourself.
Give it to the page as ``update``, and say which channel the page watches.
These lines replace the last one of the file:

.. literalinclude:: ../../../samples/reins/tutorials/live_data/src/pages/main.c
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
In :ref:`reins_real_board`, the app runs on a small display instead of a PC.
