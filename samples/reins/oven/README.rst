.. _reins-oven-sample:

Oven with a display
###################

Operate a simulated oven on a small display, made with :ref:`reins`.

Overview
********

If :ref:`reins` is new to you, start with its :ref:`tutorials <reins_tutorials>`.

The device starts with the :term:`launcher`, which shows two apps.

The app ``oven`` operates the oven:

* ``oven/main`` shows the temperature, and two buttons change the target.
  The mark in the bar is the target, so the cook sees at a glance how far the oven is.
* ``oven/timer`` sets the baking time with a slider, and starts or stops it.
  With ``CONFIG_OVEN_PAGE_TIMER_BUTTONS``, it has buttons instead of the slider, see :ref:`reins_page_versions`.
  It asks before it stops.
  The oven does not switch off when the time is over.

When the baking time is over, a :term:`system dialog` tells the cook, whatever page is open.

The app ``monitor`` only watches the oven.
Its page ``monitor/main`` shows the temperature, what the heater does, and a curve of the last 60 seconds.
The curve starts when the page opens.

.. warning::

   This is a demonstration, and the heater is a simulation.
   Do not use this code to control a real heater.
   It has no protection at all, for example against a broken sensor.

The parts of the product
========================

* :bridle_file:`samples/reins/oven/src/service/heater.c` does the work.
  It is a :term:`service` with a state machine: off, heating, holding and cooling.
  It does not use Reins, and it goes on heating whatever the display shows.
  Five times per second, and after each request, it publishes its status on the ``zbus`` channel ``heater_channel``.
* :bridle_file:`samples/reins/oven/src/service/baking.c` counts the baking time down.
  It is a service, too, and publishes on ``baking_channel``.
* :bridle_file:`samples/reins/oven/src/alarm.c` is the bridge from this service to Reins.
  It listens to the channel and opens the system dialog.
  It is not a part of the service, which has to work without a display, and not a part of a page, because a page only exists while it is visible.
* The apps ``oven`` and ``monitor`` only present the data, see below.
  Their pages :term:`watch` the channels of the services, and the two apps do not know about each other.

There is no ``main()``, because all parts start by themselves.

The files of the apps
=====================

The app ``oven`` has two pages, and each version of a page has a file of its own:

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - File in :bridle_file:`samples/reins/oven/src`
     - Content
   * - ``oven_app.c`` and ``oven_app.h``
     - The :term:`app state` with its start value and its limits, and the texts that several files need.
       The state survives a page change.
   * - ``pages/main.c``
     - The page ``oven/main``, which draws and decides in one file.
   * - ``pages/timer_slider.c`` and ``pages/timer_buttons.c``
     - The widgets of the page ``oven/timer``, one file for each version.
   * - ``pages/timer_presenter.c``
     - The decisions of both versions, for example when it asks before it stops.
   * - ``oven_widgets.c``
     - The widgets that both pages use, and their places.
   * - ``oven_de.c``
     - The German texts of both apps.

The pages read the app state directly, but only change it with the functions of ``oven_app.h``.
So the limits of the baking time are in one place.

The app ``monitor`` has a single page, with its widgets in ``pages/monitor.c`` and its decisions in ``pages/monitor_presenter.c``.
The points of the curve are in the :term:`page state`, so the curve starts again each time the page opens.

``oven_app.c`` and the presenters do not know LVGL.
The test suite :bridle_file:`tests/subsys/reins/oven_logic` builds them without it.
When a presenter is worth the effort is in :ref:`reins_app_structure`.

Requirements
************

A PC with SDL2, see :ref:`snippet-reins-sim`.

Building and Running
********************

With keys
=========

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/oven

A window opens.
Use the left mouse button as the finger on the touch panel, or the arrow keys, :kbd:`Enter` and :kbd:`Esc`.
:ref:`snippet-reins-sim` lists all keys.
Press :kbd:`Ctrl+C` in the terminal to stop.

In German
=========

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -S reins-shell -t run \
          bridle/samples/reins/oven -- -DEXTRA_CONF_FILE=german.conf

Type ``reins language de`` in the terminal.
The oven speaks German, see :ref:`reins_add_language`.

With ``german_only.conf`` instead, the oven always speaks German, and the image is smaller.

With effects
============

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/oven -- \
          -DEXTRA_CONF_FILE=effects.conf

Dialogs are translucent and have a shadow, and the page behind them is blurred, see :ref:`reins_dialog_effects`.
Long texts and bars move, see :ref:`reins_motion`.
The file needs a draw buffer for the whole display.
On a board with little RAM, remove the two lines for the blur.

With touch only
===============

This is a smaller device with 240 x 240 pixels and without any key.
The snippet is missing on purpose, because it adds the keys:

.. code-block:: console

   $ west build -b native_sim/native/64 -t run bridle/samples/reins/oven -- \
          -DEXTRA_DTC_OVERLAY_FILE=touch_only.overlay -DCONFIG_LV_COLOR_FORMAT_RGB565=y \
          -DCONFIG_OVEN_PAGE_TIMER_BUTTONS=y

The timer page has buttons here, because they are easier to touch than a slider.
Touch the house in the status bar, or the title next to it, to return to the launcher.

The alarm, without waiting
==========================

A baking time has at least one minute.
Add ``-DCONFIG_BAKING_SECONDS_PER_MINUTE=1`` to see the alarm sooner.

Without a user
==============

With ``CONFIG_HEATER_PROGRAM``, the heater runs a fixed program in a loop: 180 °C, 100 °C, off.
Open the Monitor app to watch it:

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/oven -- \
          -DCONFIG_HEATER_PROGRAM=y

.. rubric:: Sample Output

The log shows both sides: ``oven_app`` is what the user did, and ``heater_service`` is what the oven does with it.
Here the user presses :guilabel:`+10` in the oven app, sets the baking time and goes back.
When the oven is hot, the user goes home and opens the Monitor app.
The lines for the single keys are left out:

.. code-block:: none

   <inf> heater_service: Heating
   <inf> reins_lvgl: LVGL backend initialized, display sdl_dc, 320 x 240
   <inf> reins: Started: launcher/main
   <inf> reins: Open: oven/main
   <inf> oven_app: Button +10
   <inf> heater_service: Target 190 °C
   <inf> oven_app: Button Timer
   <inf> reins: Open: oven/timer
   <inf> oven_app: Baking time 45 min
   <inf> reins: Back: oven/main
   <inf> heater_service: Target reached, 190 °C
   <inf> reins: Home: launcher/main
   <inf> reins: Open: monitor/main
   <inf> reins: Home: launcher/main
