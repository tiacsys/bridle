.. _reins_add_picture:

Put a picture behind a page
###########################

A page names the large pictures that it needs, for example its background.
Reins takes care of them, so the page never loads or frees a picture.

You need a :file:`.png`, :file:`.jpg` or :file:`.svg` file, and the Python packages in :file:`zephyr/requirements-reins.txt`.

#. Enable :kconfig:option:`CONFIG_REINS_ASSETS`:

   .. code-block:: cfg

      CONFIG_REINS_ASSETS=y

#. Name the file in :file:`CMakeLists.txt`:

   .. code-block:: cmake

      reins_assets(assets/kitchen.jpg)

   The build makes a picture as large as the display.
   If the file has another shape, the build cuts off its edges.
   For another size, for example because your product turns the display, add it: ``SIZE 240x320``.

#. Include the generated header, name the asset in the definition of the page, and show it in ``open``:

   .. literalinclude:: ../../../subsys/reins/apps/gallery/gallery_picture.c
      :language: c
      :start-at: static int morning_open
      :end-before: lv_obj_set_flex_flow

   .. literalinclude:: ../../../subsys/reins/apps/gallery/gallery_picture.c
      :language: c
      :start-at: REINS_PAGE_DEFINE(gallery, morning
      :end-at: .assets

   The name of the asset is ``asset_`` and the name of the file.
   If the page uses an asset that it does not name, the log has an error, and the page has its plain background.

To show a picture on a widget instead, create an image and call :c:func:`reins_lvgl_set_asset`.

Change how much of the picture is visible
*****************************************

The color of the background covers most of the picture, so that all texts are easy to read, whatever the picture shows.
In Chestnut, 17 % of the picture is visible.

If your pictures are dark, or no text is directly in front of them, show more:

.. code-block:: cfg

   CONFIG_REINS_LVGL_THEME_CHESTNUT_PICTURE=40

Then look at each page with a picture yourself, because Reins cannot promise any more that its texts are easy to read.

Know the costs
**************

A picture needs 2 bytes of flash for each pixel, and 3 bytes if parts of it are transparent.
One picture for a display with 320 x 240 pixels needs 150 KB.
LVGL draws it directly from flash, so it needs no RAM.
