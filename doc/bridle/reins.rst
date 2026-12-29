.. _reins:

Reins
#####

Reins is a small GUI environment for devices with a display.
It does for Zephyr what a desktop environment does for a PC: it knows which apps exist, and it manages their pages.
Everything is configured at build time, so it also fits on small devices.

.. warning::

   Reins is experimental and still incomplete, see :ref:`reins_state`.

What Reins does
***************

A product consists of :term:`apps <app>`, and each app of one or more :term:`pages <page>`.
Reins takes care of what all of them have in common:

* **Apps** register themselves.
  They can come from |BRIDLE|, from the product or from any other Zephyr module, and nobody has to maintain a list of them.
* **Pages** open and close, and the user can go back.
  Only visible pages need memory.
* **Input devices** are described in the devicetree.
  A page learns that the user wants to go back, and not which button it was.
* **A theme** gives all pages the same look.
  A product can replace it without changing the apps.
* **Layouts** divide a page, and add a button that leads back if the device has no key for it.
* **The status bar** shows on every page where the user is and what time it is, and leads home.

The pages draw their content with `LVGL <https://lvgl.io/>`__.
Reins only adds a few :term:`components <component>`, such as a list, that look the same in all apps.

How the parts fit together
**************************

.. graphviz::
   :caption: A product with Reins
   :alt: Services and apps exchange data. Apps use Reins and LVGL. Input devices send actions to Reins, and LVGL draws on the display.

   digraph reins {
      rankdir=LR;
      node [shape=box, style=rounded, fontname="sans-serif", fontsize=11];
      edge [fontname="sans-serif", fontsize=10];

      services [label="Services\nheater, sensors, ..."];
      apps [label="Apps\nand their pages"];
      reins [label="Reins\nnavigation, focus, theme"];
      lvgl [label="LVGL\nwidgets"];
      input [label="Buttons, keypad,\nknob, joystick"];
      touch [label="Touch panel"];
      display [label="Display"];

      services -> apps [label="data", dir=both];
      apps -> reins [label="pages", dir=both];
      apps -> lvgl [label="draw"];
      reins -> lvgl;
      input -> reins [label="actions"];
      touch -> lvgl;
      lvgl -> display;
   }

The actual work of the device belongs into services, which do not know anything about the display.
An oven has to keep its temperature, whatever page is open.
An app only presents the data and passes on what the user wants.

.. _reins_state:

What works today
****************

* Pages on one display with LVGL, with a :term:`back stack`
* Operation by touch, buttons, keypad, knob and joystick
* A :term:`launcher` that lists all apps, and :ref:`layouts <reins_layouts>` for their pages
* Pages that show new values of a service at once, see :ref:`reins_data_updates`
* A :ref:`status bar <reins_status_bar_reference>` with a clock and items of your own
* The theme Chestnut, and themes of your own
* A gallery that shows all elements in the theme, see :ref:`reins-gallery-sample`
* A simulator for the PC, see :ref:`snippet-reins-sim`

Texts are available in English and German, see :ref:`reins_add_language` for other languages.

Where to start
**************

* **Try it:** the samples :ref:`reins-launcher-sample` and :ref:`reins-oven-sample` run on a PC, so you do not need a board.
* **Learn it:** the :ref:`tutorials <reins_tutorials>` start with an app of about 30 lines, and lead to a small oven on a real board.
* **Solve a task:** the :ref:`how-to guides <reins_howto>` show the steps, for example to connect a button.
* **Understand it:** the :ref:`explanations <reins_explanation>` tell why Reins works as it does.
* **Look it up:** the :ref:`reference <reins_reference>` contains the API, error messages and terms.

.. toctree::
   :hidden:

   reins/tutorials
   reins/howto
   reins/explanation
   reins/reference
