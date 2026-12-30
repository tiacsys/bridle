.. _reins-gallery-sample:

Gallery of all elements
#######################

See all elements of :ref:`reins` in one :term:`theme`: colors, text sizes, spaces, widgets, components and layouts.

Overview
********

The gallery is for developers.
It helps you to write a theme or to select a :term:`role` for a page.

It is an app of Reins, so this sample has no code.
The file :bridle_file:`samples/reins/gallery/prj.conf` enables the app and makes it the :term:`home page`.
To see the gallery in your own product, see :ref:`reins_write_theme`.

.. list-table::
   :header-rows: 1

   * - Page
     - Content
   * - ``gallery/colors``
     - Each color with the name of its role.
       If a role is for text, the row shows this text on each background that it can have.
   * - ``gallery/fonts``
     - Each text size
   * - ``gallery/spaces``
     - Each space, as the distance between two blocks
   * - ``gallery/widgets``
     - A slider and a button in each state: normal, focused, edited, pressed and disabled.
       The user cannot edit a button, so it does not have this state.
   * - ``gallery/buckles``
     - Rows of a list, and bars with buttons, in each state
   * - ``gallery/dialogs``
     - One :term:`dialog` of each kind.
       The last row shows the answer.
   * - ``gallery/effects``
     - Each effect, and if it is on, see :ref:`reins_dialog_effects` and :ref:`reins_motion`.
       The rows for dialogs are only about the effects of Chestnut.
       Select a row to see the effect.
       A long text moves in the row itself.
   * - ``gallery/bar``
     - A bar, and buttons that change its value.
       The page ``gallery/effects`` opens it if bars move.
   * - ``gallery/morning``, ``gallery/evening``
     - Texts in front of a picture, only with :kconfig:option:`CONFIG_REINS_ASSETS`, see :ref:`reins_add_picture`.
   * - ``gallery/list``, ``gallery/content``, ``gallery/plain``
     - The three :ref:`layouts <reins_layouts>`.
       You can operate the widgets on these pages.

The states on the pages ``gallery/widgets`` and ``gallery/buckles`` are fixed.
You cannot operate these widgets.

The script :bridle_file:`scripts/reins/record.py` makes the animated pictures of this documentation from the gallery.
Run it again after a change of the theme.

Requirements
************

A PC with SDL2, see :ref:`snippet-reins-sim`.

Building and Running
********************

With keys
=========

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/gallery

A window opens.
Use the left mouse button as the finger on the touch panel, or the arrow keys, :kbd:`Enter` and :kbd:`Esc`.
:ref:`snippet-reins-sim` lists all keys.
Press :kbd:`Ctrl+C` in the terminal to stop.

With touch only
===============

This is a smaller device with 240 x 240 pixels and without any key.
The snippet is missing on purpose, because it adds the keys:

.. code-block:: console

   $ west build -b native_sim/native/64 -t run bridle/samples/reins/gallery -- \
          -DEXTRA_DTC_OVERLAY_FILE=touch_only.overlay -DCONFIG_LV_COLOR_FORMAT_RGB565=y

Touch the house in the status bar, or the title next to it, to return to the start page.

With effects
============

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/gallery -- \
          -DEXTRA_CONF_FILE=effects.conf

Open the page ``gallery/effects``.
Without this file, all effects are off.

With pictures from files
========================

Here the pictures behind the pages ``gallery/morning`` and ``gallery/evening`` are in a file system, and there is only RAM for one of them:

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/gallery -- \
          -DEXTRA_CONF_FILE=files.conf -DEXTRA_DTC_OVERLAY_FILE=files.overlay

With another theme
==================

This command shows the gallery in Meadow, the theme of the tests:

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bridle/samples/reins/gallery -- \
          -DEXTRA_ZEPHYR_MODULES=$PWD/bridle/tests/subsys/reins/external_theme \
          -DCONFIG_MEADOW_THEME=y

Meadow has no style for a slider, so only the frames of the sliders are visible.
Its fonts have no symbols, but the icons do not come from a font, so they are all there.

.. rubric:: Sample Output

The user opens two pages with the keys.
The first key only shows the focus:

.. code-block:: none

   <inf> reins_lvgl: LVGL backend initialized, display sdl_dc, 320 x 240
   <inf> reins: Started: gallery/main
   <inf> reins: Action next
   <inf> reins: Action select
   <inf> reins: Open: gallery/colors
   <inf> reins: Action back
   <inf> reins: Home: gallery/main
   <inf> reins: Action next
   <inf> reins: Action select
   <inf> reins: Open: gallery/fonts
