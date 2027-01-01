.. _reins_change_the_look:

Change the look of a product
############################

The :term:`theme` decides what all pages look like.
|BRIDLE| comes with Chestnut, a dark theme with the font Montserrat in three sizes.
A product can use other fonts in Chestnut, or a theme of its own.
The pages do not change, because they only use :term:`roles <role>`.

Use other fonts in Chestnut
***************************

#. Disable the fonts of Chestnut in the :file:`prj.conf` of the product, and enable the fonts of LVGL that you need instead:

   .. code-block:: cfg

      CONFIG_REINS_LVGL_THEME_CHESTNUT_MONTSERRAT=n
      CONFIG_LV_FONT_MONTSERRAT_16=y

#. Define one font for each role in a source file of the product:

   .. code-block:: c

      #include <bridle/reins/backends/lvgl_theme.h>

      LV_FONT_DECLARE(my_font_12);
      LV_FONT_DECLARE(my_font_40);

      const lv_font_t *const reins_lvgl_chestnut_fonts[REINS_LVGL_FONT_COUNT] = {
              [REINS_LVGL_FONT_SMALL] = &my_font_12,
              [REINS_LVGL_FONT_NORMAL] = &lv_font_montserrat_16,
              [REINS_LVGL_FONT_LARGE] = &my_font_40,
      };

The font converter of LVGL makes ``my_font_12`` and ``my_font_40`` from a font file.

Fonts that no role uses do not get into the image.
The normal font is also the default font of LVGL, so there is no additional one for it.

.. _reins_select_transition:

Select how pages change
***********************

By default, pages slide in the simulator and change at once on a real device.
A :term:`transition` draws the whole display several times, and not every display is fast enough for that.

#. Select the transition in the :file:`prj.conf` of the product:

   .. code-block:: cfg

      CONFIG_REINS_TRANSITION_SLIDE=y

   To change pages at once, also in the simulator, use :kconfig:option:`CONFIG_REINS_TRANSITION_NONE` instead.

#. If 200 ms are too short or too long, set the duration in milliseconds:

   .. code-block:: cfg

      CONFIG_REINS_TRANSITION_DURATION=300

#. Look at the transition on the real device.
   If it is not smooth, use a longer duration, or no transition.

#. Check the widget memory, see :ref:`reins_reduce_memory`.
   A transition needs both pages and a reserve of 2.5 KB.
   If there is less, the page changes at once.

The product selects one transition for all pages.
A page or an app cannot select its own.

Use your own theme
******************

If other fonts are not enough, the product brings its own colors, spaces and styles, see :ref:`reins_write_theme`.
