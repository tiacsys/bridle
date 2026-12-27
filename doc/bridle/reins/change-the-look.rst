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

Use your own theme
******************

#. Add the theme to the choice in the :file:`Kconfig` of the product.
   It selects the fonts and the parts of LVGL that it needs:

   .. code-block:: kconfig

      choice REINS_LVGL_THEME

      config MY_THEME
              bool "My theme"
              select LV_FONT_MONTSERRAT_16
              select LV_FONT_MONTSERRAT_24

      endchoice

      source "Kconfig.zephyr"

#. Select it in the :file:`prj.conf`:

   .. code-block:: cfg

      CONFIG_MY_THEME=y

#. Define :c:var:`reins_lvgl_theme` in a source file of the product, with a color and a font for each role:

   .. code-block:: c

      #include <bridle/reins/backends/lvgl_theme.h>

      static const uint32_t colors[REINS_LVGL_COLOR_COUNT] = {
              [REINS_LVGL_COLOR_BACKGROUND] = REINS_LVGL_RGB(0xffffff),
              [REINS_LVGL_COLOR_TEXT] = REINS_LVGL_RGB(0x000000),
              /* and all other roles */
      };

      static const lv_font_t *const fonts[REINS_LVGL_FONT_COUNT] = {
              [REINS_LVGL_FONT_SMALL] = &lv_font_montserrat_16,
              [REINS_LVGL_FONT_NORMAL] = &lv_font_montserrat_16,
              [REINS_LVGL_FONT_LARGE] = &lv_font_montserrat_24,
      };

      const struct reins_lvgl_theme reins_lvgl_theme = {
              .colors = colors,
              .fonts = fonts,
              .init = my_init,
              .apply = my_apply,
              .page = my_page,
      };

#. Write the functions that you need, see :c:struct:`reins_lvgl_theme`:

   * ``init`` prepares the styles.
     To start from a theme of LVGL, make it the parent here.
   * ``apply`` adds the styles to each new widget.
     Styles for a state such as ``LV_STATE_PRESSED`` or ``LV_STATE_FOCUS_KEY`` show the user what a widget is doing and which one is active.
     Without touch, ``LV_STATE_FOCUS_KEY`` is the :term:`focus`, and ``LV_STATE_EDITED`` means that the user changes a value.
   * ``page`` styles the container of a page, for example without a border.

If a color or a font is missing, Reins stays off, and the log contains its role:

.. code-block:: none

   <err> reins_lvgl: The theme has no REINS_LVGL_COLOR_ERROR

A small but complete theme is in :bridle_file:`tests/subsys/reins/theme`.
Chestnut itself, which builds on a theme of LVGL, is in :bridle_file:`subsys/reins/backends/lvgl/themes/chestnut.c`.
