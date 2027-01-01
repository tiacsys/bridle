.. _reins_add_icon:

Add an icon
###########

An icon starts as an SVG file.
Name it in CMake, and the build makes a picture in the format of LVGL.
Only the icons that you name are in the image.

There are two kinds:

.. list-table::
   :header-rows: 1
   :widths: 15 45 40

   * - Kind
     - Color
     - Use it for
   * - Symbol
     - the one of the text next to it, so it also shows if a row is disabled
     - rows and buttons
   * - Icon
     - its own colors
     - apps, tiles and dialogs

Name the icon in CMake
**********************

Add this to the :file:`CMakeLists.txt` of the app, after ``project()``:

.. code-block:: cmake

   reins_icons(SYMBOLS notifications COLOR lightbulb)

The build stops if the name does not exist, and tells which names Reins has.

If your app is a module of its own, CMake has to read Bridle first.
Add this to its :file:`zephyr/module.yml`:

.. code-block:: yaml

   build:
     depends:
       - bridle

.. rubric:: More icons

The symbols come from `Material Symbols`_, and the icons from `Fluent UI System Icons`_.
Reins only has the files that it uses itself.
Get any other one with its name:

.. code-block:: console

   $ bridle/scripts/reins/icons.py fetch material thermostat -o bake/icons

Then name the file instead of the icon.
In the same way, you can use an SVG file of your own:

.. code-block:: cmake

   reins_icons(SYMBOLS icons/thermostat.svg COLOR icons/our_logo.svg)

A symbol only takes the shape of the file, so its colors do not matter.
Each picture is a square.
If the drawing is not, there is empty space on two sides.
Check the license of a file before you deliver a product with it.

Show it
*******

Include the header that the build makes, and give the icon to a row:

.. literalinclude:: ../../../subsys/reins/apps/gallery/gallery_layouts.c
   :language: c
   :dedent: 2
   :start-at: .id = "row-symbol"
   :end-at: .icon_id = &symbol_notifications

.. code-block:: c

   #include <reins_icons.h>

The names in C are ``symbol_<name>`` and ``icon_<name>``.

For a widget of your own, create an image and call :c:func:`reins_lvgl_set_icon`:

.. code-block:: c

   lv_obj_t *image = lv_image_create(button);

   if (image == NULL) {
           return -ENOMEM;
   }
   reins_lvgl_set_icon(image, &symbol_notifications, REINS_ICON_SMALL);

Choose the size
***************

Without ``SIZES``, an icon is small.
If you need a large one, or both, say so:

.. code-block:: cmake

   reins_icons(COLOR lightbulb SIZES SMALL LARGE)

.. list-table::
   :header-rows: 1
   :widths: 40 15 20 25

   * - Size
     - Pixels
     - Flash of a symbol
     - Flash of an icon
   * - ``SMALL``, :kconfig:option:`CONFIG_REINS_ICON_SMALL`
     - 24
     - 0.6 KB
     - 1.7 KB
   * - ``LARGE``, :kconfig:option:`CONFIG_REINS_ICON_LARGE`
     - 48
     - 2.3 KB
     - 6.8 KB

For the icon of an app, write ``LAUNCHER`` instead of ``SIZES``, see :ref:`reins_show_in_launcher`.

LVGL draws the pictures from flash, so they need no RAM.

.. _Material Symbols: https://fonts.google.com/icons
.. _Fluent UI System Icons: https://github.com/microsoft/fluentui-system-icons
