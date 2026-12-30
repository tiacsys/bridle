.. _reins_theme_roles:

Roles of a theme
################

A page asks for a :term:`role`, and the :term:`theme` answers with a color, a font or a space.
If a theme does not set a mandatory role, Reins stays off.
An optional role then has its default.

Colors
******

A page gets a color with :c:func:`reins_lvgl_color`.

.. list-table::
   :header-rows: 1
   :widths: 35 45 20

   * - Role
     - Used for
     - If it is not set
   * - :c:enumerator:`REINS_LVGL_COLOR_BACKGROUND`
     - the page
     - error
   * - :c:enumerator:`REINS_LVGL_COLOR_SURFACE`
     - something that stands out from the page, such as a row of a list or the status bar
     - error
   * - :c:enumerator:`REINS_LVGL_COLOR_TEXT`
     - text on the background or on a surface
     - error
   * - :c:enumerator:`REINS_LVGL_COLOR_TEXT_MUTED`
     - less important text on the background or on a surface
     - error
   * - :c:enumerator:`REINS_LVGL_COLOR_PRIMARY`
     - buttons, curves, and large text that the user has to notice first
     - error
   * - :c:enumerator:`REINS_LVGL_COLOR_ON_PRIMARY`
     - text on the primary color
     - error
   * - :c:enumerator:`REINS_LVGL_COLOR_ERROR`
     - text and symbols for errors, on the background or on a surface
     - error
   * - :c:enumerator:`REINS_LVGL_COLOR_FOCUS`
     - the frame around the active widget
     - the color of the text

Text needs a contrast of 4.5 to its background.
Large text, frames and curves need 3.
:c:func:`reins_lvgl_check_contrast` checks this.

A surface does not have much contrast to the background.
If the user must see its edge, it needs a frame.

Fonts
*****

A page gets a font with :c:func:`reins_lvgl_font`.
All of these roles are mandatory.

.. list-table::
   :header-rows: 1
   :widths: 35 45 20

   * - Role
     - Used for
     - Chestnut
   * - :c:enumerator:`REINS_LVGL_FONT_SMALL`
     - additional information, such as a unit
     - 14 pixels
   * - :c:enumerator:`REINS_LVGL_FONT_NORMAL`
     - everything else, this is the default on a page
     - 18 pixels
   * - :c:enumerator:`REINS_LVGL_FONT_LARGE`
     - what matters most on a page, such as a temperature
     - 28 pixels

Spaces
******

A page gets a space in pixels with :c:func:`reins_lvgl_spacing`.
All of these roles are optional.

.. list-table::
   :header-rows: 1
   :widths: 35 35 20 10

   * - Role
     - Used for
     - If it is not set
     - Chestnut
   * - :c:enumerator:`REINS_LVGL_SPACING_SMALL`
     - between things that belong together
     - half of the normal space
     - 4
   * - :c:enumerator:`REINS_LVGL_SPACING_NORMAL`
     - between two widgets, and at the edge of a page
     - 8
     - 8
   * - :c:enumerator:`REINS_LVGL_SPACING_LARGE`
     - inside of a widget, next to its text
     - 1.5 times the normal space
     - 12

The frame around the active widget must fit in the normal space.
In Chestnut, it needs 6 pixels.

Dialogs
*******

A dialog of Reins uses the roles above.
A theme can add effects in :c:member:`reins_lvgl_theme.dialog`.
This function is optional.
Without it, a dialog is plain:

.. list-table::
   :header-rows: 1
   :widths: 30 35 35

   * - Part
     - Plain
     - Effects of Chestnut, all off by default
   * - The page behind the dialog
     - with :kconfig:option:`CONFIG_REINS_DIALOG_DIM`, the color of the background covers a part of it
     - blur with a radius of 12 pixels
   * - Box
     - the color of a surface, a frame of 2 pixels in the color of less important text
     - 80 % opaque if the page is dimmed, otherwise 90 %
   * - Around the box
     - nothing
     - black shadow with a width of 20 pixels, 4 pixels further down than the box

If the box is translucent, the page changes the color behind the text.
:c:func:`reins_lvgl_check_dialog_contrast` checks that the user can read the text over a white and over a black page.

Pictures behind a page
**********************

A page can have a :ref:`picture as its background <reins_add_picture>`.
:c:member:`reins_lvgl_theme.picture_opa` says how much of it the user sees, and the color of the background covers the rest.
Without this member, 10 % is visible.
In Chestnut, it is 17 %, see :kconfig:option:`CONFIG_REINS_LVGL_THEME_CHESTNUT_PICTURE`.

:c:func:`reins_lvgl_check_picture_contrast` checks that the user can read the text over a white and over a black picture.
