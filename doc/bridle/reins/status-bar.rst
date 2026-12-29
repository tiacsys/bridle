.. _reins_status_bar_reference:

Status bar
##########

The :term:`status bar` is the line at the top of the display.
Reins shows it on every page, so a page does not have to do anything for it.
It is enabled by default if the product uses LVGL.

From the start to the end, it contains:

* the :ref:`control <reins_status_bar_control>`, a symbol that leads home or back
* the title of the page, the third parameter of :c:macro:`REINS_PAGE_DEFINE`
* the items, for example the clock, see :ref:`reins_add_status_item`

A title that is too long ends with dots.
The bar never takes the :term:`focus`, so nobody has to go through it with keys.

Select the bar
**************

.. list-table::
   :header-rows: 1

   * - Option
     - Effect
   * - :kconfig:option:`CONFIG_REINS_STATUS_BAR_BRIDLE`
     - the bar of |BRIDLE|, with the colors and fonts of the :term:`theme`
   * - :kconfig:option:`CONFIG_REINS_STATUS_BAR_PRODUCT`
     - a bar that the product draws itself
   * - :kconfig:option:`CONFIG_REINS_STATUS_BAR_NONE`
     - no bar, each page gets the whole display

A product with its own bar defines :c:struct:`reins_lvgl_status_bar`.
Reins decides when the bar is visible and what it has to show, and the product draws it.
If your bar shortens a text itself, tell this with ``has_shortened``, so that your stories :ref:`find it <reins_texts_that_fit>`.

:kconfig:option:`CONFIG_REINS_STATUS_BAR_HEIGHT` is the height in pixels.
The default is 24, or 32 if the bar has a control, so that a finger can hit it.

A single page can hide the bar, for example to show a picture on the whole display:

.. code-block:: c

   REINS_PAGE_DEFINE(gallery, picture, &picture_title, struct reins_no_state,
                     .open = picture_open, .hide_status_bar = true);

.. _reins_status_bar_control:

The control
***********

The control and the title are one area, so the user can touch either of them.
Keys cannot reach it, use the :term:`actions <action>` back and home for them.

.. list-table::
   :header-rows: 1

   * - Option
     - Effect of a touch
   * - :kconfig:option:`CONFIG_REINS_STATUS_BAR_CONTROL_HOME`
     - opens the :term:`home page`, this is the default if the device has a touch panel
   * - :kconfig:option:`CONFIG_REINS_STATUS_BAR_CONTROL_BACK`
     - the same as the action back, so a page can handle it in ``action``
   * - :kconfig:option:`CONFIG_REINS_STATUS_BAR_CONTROL_NOTHING`
     - nothing, there is no symbol

The home page never has a control, because it would do nothing there.

Reins learns from the devicetree whether there is a touch panel, see :kconfig:option:`CONFIG_REINS_TOUCH`.
If there is one, but neither a control nor a key for home or back, the build shows this warning:

.. code-block:: none

   The device has a touch panel, but no way to the home page.

Then the user can only leave a page that has a button for it.

Items and space
***************

The item with the highest priority is at the end of the bar.
If there is not enough space, the items with the lowest priority disappear first.
As soon as one item does not fit, all less important ones are hidden, too.
A long title keeps at least 40 % of the space.

.. _reins_status_clock:

The clock
*********

The clock is an item with the priority :kconfig:option:`CONFIG_REINS_STATUS_CLOCK_PRIORITY`.
:kconfig:option:`CONFIG_REINS_STATUS_CLOCK` removes it if it is disabled.

It shows the system time of Zephyr as ``12:45``.
As long as nobody has set the time, it shows ``--:--``.
Every time before the year 2000 counts as not set.

Zephyr does not tell anybody that the time was set.
So tell the status bar after that, otherwise the clock can be wrong until another page opens:

.. code-block:: c

   sys_clock_settime(SYS_CLOCK_REALTIME, &time);
   reins_status_bar_refresh();

The clock wakes the device up once a minute, when the minute changes.
It does not do that while the time is not set, or while the bar is hidden.

There are no time zones.
The system time of Zephyr is meant to be UTC, and the clock shows it without a change.
To show the local time, the product has to set the system time to the local time.

For tests
*********

``reins screen`` reports the parts of the bar with these ids, see :ref:`reins_shell_commands`:

.. list-table::
   :header-rows: 1

   * - Id
     - Part
   * - ``status-title``
     - the title, as the user sees it: if it is too long, with dots
   * - ``status-home``, ``status-back``
     - the control, if there is one on this page
   * - ``status-clock``
     - the clock
   * - ``status-<name>``
     - any other item, with the name from :c:macro:`REINS_STATUS_ITEM_DEFINE`
