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
      :end-before: static int evening_open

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

Load the pictures from files
****************************

If the pictures need too much of the flash that contains the code, put them into a file system, for example on an external flash or an SD card.
The pages stay as they are.

#. Choose files, and name their folder:

   .. code-block:: cfg

      CONFIG_REINS_ASSETS=y
      CONFIG_REINS_ASSETS_FILES=y
      CONFIG_REINS_ASSETS_PATH="/lfs/reins"

#. Mount the file system before Reins starts, for example with ``automount`` in the devicetree.

#. Copy the files with the ending :file:`.bin` from the folder :file:`reins_assets` in the build folder to the device.
   FAT needs :kconfig:option:`CONFIG_FS_FATFS_LFN` for names with more than 8 letters.
   The simulator does this itself.

A page opens at once, and its pictures follow when they are in RAM.
A background can appear slowly, see :kconfig:option:`CONFIG_REINS_ASSETS_FADE`.
If the user leaves the page before that, Reins stops loading.

If a file is missing, damaged or too large, the page keeps its plain background, and the log says why.
Reins tries it again the next time that the page opens.

Choose the budget
=================

The pictures have memory of their own, :kconfig:option:`CONFIG_REINS_ASSETS_BUDGET`.
It has to be enough for all pictures of one page.
If your pictures have different sizes, add some reserve, because the free space can be in several pieces.

.. list-table::
   :header-rows: 1
   :widths: 40 60

   * - Budget
     - What the user sees
   * - one page
     - Each time that a page with another picture opens, the picture comes after the page.
       During a transition, the new page has no picture yet.
   * - two pages or more
     - The pictures of the last pages are still there when the user goes back.

A picture stays in RAM until another one needs the space.
Then the one goes that no page has used for the longest time.
