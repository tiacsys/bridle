.. _reins_layouts:

Layouts
#######

A :term:`layout` divides the :term:`container` of a page, so that a page needs only a few lines and works on every device.
A page calls one of the functions at the start of ``open``.
They need :kconfig:option:`CONFIG_REINS_LAYOUTS`, which the :term:`launcher` enables, too.

.. list-table::
   :header-rows: 1

   * - Layout
     - Content
     - Use it for
   * - :c:func:`reins_layout_list`
     - rows from top to bottom
     - settings, choices, a menu
   * - :c:func:`reins_layout_content`
     - free space, with one or two buttons below it
     - a value and what the user can do with it
   * - :c:func:`reins_layout_plain`
     - only free space, up to the edges of the display
     - a picture, a text

Each function returns the container for the content, or ``NULL`` if there is not enough memory.
Then ``open`` returns an error, and Reins cleans up.

If the content does not fit, it scrolls.
Rows and buttons are 44 pixels high, so that a finger can hit them.
The layouts are made for displays with 240 x 240 pixels or more.

List
****

.. literalinclude:: ../../../samples/reins/launcher/src/lamp/pages/color.c
   :language: c
   :start-at: static int color_open
   :end-before: REINS_PAGE_DEFINE

:c:func:`buckle_list_add` adds a row.
A row has a title, and it can have an :ref:`icon <reins_add_icon>` at the start and a value at the end.
It opens a page, calls a function, or both, see :c:struct:`buckle_row`.
:c:func:`buckle_list_set_value` changes the value while the page is open.

A title that is too long ends with dots.
The theme can also move it, see :ref:`reins_motion`.
The value gets up to half of the width.

Content with actions
********************

.. literalinclude:: ../../../samples/reins/launcher/src/lamp/pages/brightness.c
   :language: c
   :start-at: static int brightness_open
   :end-before: page->lamp

There can be up to two buttons.
Keep their titles short: on a display with 240 pixels and with the button that leads back, there is space for about seven letters each.

.. _reins_back_button:

The button that leads back
**************************

Each layout adds a button with an arrow at the bottom start if there is no other way back.
The page does not have to do anything for it.

.. list-table::
   :header-rows: 1

   * - The device offers
     - Home page
     - Next to the home page
     - All other pages
   * - neither back nor home
     - no button
     - button
     - button
   * - only home
     - no button
     - no button
     - button
   * - back
     - no button
     - no button
     - no button

"Next to the home page" means that back leads to the home page.
A page that was opened directly is not next to it if back leads to the default page of its app first, see :ref:`reins_back_and_home`.
The device offers back or home if the devicetree maps a key to the :term:`action`, see :ref:`reins_map_buttons`, or if it is the :ref:`control in the status bar <reins_status_bar_control>`.
With a touch panel, this control leads home by default.
It does not count on a page that hides the status bar.
For Reins, the button is the same as the action back, so a page can also handle it in ``action``.

If there are no buttons at all, the content gets the whole page.

A page that does not use a layout can ask with :c:func:`reins_needs_back_button`.
:c:func:`reins_can` tells whether the device offers any other action.

Components
**********

The rows and buttons are :term:`components <component>` of Buckles, the component library of Reins.
You can also use them without a layout, see :ref:`the API reference <reins_api>`.
They take their colors, fonts and spaces from the :term:`theme`.
