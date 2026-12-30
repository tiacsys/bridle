.. _reins-launcher-sample:

Launcher with two apps
######################

Start small apps from a list and return to it, with keys or only with touch, made with :ref:`reins`.

Overview
********

If :ref:`reins` is new to you, start with its :ref:`tutorials <reins_tutorials>`.

The device starts with the :term:`launcher`.
It comes with Reins, and shows the two apps of this sample:

* ``lamp`` has a list of settings on its main page.
  One of them changes at once, and the other two open a page.
  The app only remembers the settings, there is no real lamp.
* ``about`` shows some information about the device.

The :term:`status bar` at the top shows the title of the page and the clock.
While the lamp is on, it also shows an item of the lamp app.
With a width of 240 pixels, this item is hidden on pages with a long title.
The device has no source for the time, so the clock shows ``--:--``.

The apps do not know the launcher.
They only have an icon and say in which order they want to appear, see :ref:`reins_show_in_launcher`.
To see them as a grid of tiles, add ``-DCONFIG_REINS_APP_LAUNCHER_PAGE_MAIN_GRID=y`` to the commands below.

Each page uses a :term:`layout`:

.. list-table::
   :header-rows: 1

   * - Layout
     - Pages
   * - list
     - ``lamp/main``, ``lamp/color``
   * - content with actions
     - ``lamp/brightness``, ``about/main``
   * - plain
     - ``about/license``

The files of the apps
=====================

Each app has a folder in :bridle_file:`samples/reins/launcher/src`.
``lamp_app.c`` contains the :term:`app state` of the lamp with its start values and limits, and its item in the status bar.
Whether the lamp is on is not in the app state, because the status bar needs it, too.
``about_app.c`` contains a function that both pages of this app use.
Each page is a file in :file:`pages`.
``launcher_de.c`` contains the German texts of both apps.
:ref:`reins_app_structure` explains this structure.

Requirements
************

A PC with SDL2, see :ref:`snippet-reins-sim`.

Building and Running
********************

With keys
=========

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/launcher

A window opens.
Use the left mouse button as the finger on the touch panel, or the arrow keys, :kbd:`Enter` and :kbd:`Esc`.
:ref:`snippet-reins-sim` lists all keys.
Press :kbd:`Ctrl+C` in the terminal to stop.

With touch only
===============

This is a smaller device with 240 x 240 pixels and without any key.
The snippet is missing on purpose, because it adds the keys:

.. code-block:: console

   $ west build -b native_sim/native/64 -t run bridle/samples/reins/launcher -- \
          -DEXTRA_DTC_OVERLAY_FILE=touch_only.overlay -DCONFIG_LV_COLOR_FORMAT_RGB565=y

Touch the house in the status bar, or the title next to it, to return to the launcher.
The pages behind the main page of an app now also have a button with an arrow at the bottom, which leads back.
The code of the apps is the same.

In German
=========

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -S reins-shell -t run \
          bridle/samples/reins/launcher -- -DCONFIG_REINS_LANGUAGE_DE=y \
          -DCONFIG_REINS_SETTINGS=y -DCONFIG_ZBUS=y

Type ``reins language de`` in the terminal.
The apps speak German, see :ref:`reins_add_language`.

.. rubric:: Sample Output

The user switches the lamp on, selects another color and returns to the launcher:

.. code-block:: none

   <inf> reins_lvgl: LVGL backend initialized, display sdl_dc, 320 x 240
   <inf> reins: Started: launcher/main
   <inf> reins: Open: lamp/main
   <inf> reins: Action next
   <inf> reins: Action select
   <inf> lamp: The lamp is on
   <inf> reins: Action next
   <inf> reins: Action next
   <inf> reins: Action select
   <inf> reins: Open: lamp/color
   <inf> reins: Action next
   <inf> reins: Action next
   <inf> reins: Action next
   <inf> reins: Action select
   <inf> lamp: Color green
   <inf> reins: Back: lamp/main
   <inf> reins: Action home
   <inf> reins: Home: launcher/main
