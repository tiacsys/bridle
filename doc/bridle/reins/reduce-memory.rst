.. _reins_reduce_memory:

Reduce memory use
#################

A firmware with Reins does not fit, or you need the memory for something else.
This guide shows what needs how much, and what you can switch off.

The smallest target of Reins is the RP2040, with 264 KB of RAM.
There, a small app with two pages needs 66 to 70 KB of RAM and 354 KB of flash, and most of that is LVGL.

Find out what needs the memory
******************************

Give the script :bridle_file:`scripts/reins/memory_report.py` the folder of your build:

.. code-block:: console

   $ bridle/scripts/reins/memory_report.py build

It works for all boards whose linker has the memory regions ``RAM`` and ``FLASH``.
This is the result for the app of the lesson :ref:`reins_second_page`, on a Raspberry Pi Pico with the :ref:`waveshare_pico_lcd_1_3`:

.. list-table::
   :header-rows: 1

   * - Part
     - RAM
     - Flash
   * - LVGL: widget memory
     - 32768
     - 0
   * - LVGL: draw buffers
     - 11520
     - 0
   * - LVGL: fonts
     - 0
     - 69980
   * - LVGL: everything else
     - 892
     - 236451
   * - State of app bake
     - 8
     - 0
   * - State of app launcher
     - 0
     - 0
   * - Reins: launcher
     - 0
     - 204
   * - Reins: page pool
     - 2048
     - 0
   * - Reins: everything else
     - 975
     - 10390
   * - Application
     - 0
     - 844
   * - Zephyr
     - 3546
     - 32086
   * - Stacks
     - 15360
     - 0
   * - Rest: other modules and toolchain
     - 40
     - 6084
   * - Rest: texts of all parts, merged by the linker
     - 0
     - 6177
   * - Rest: gaps
     - 11
     - 12
   * - Total
     - 67168
     - 362228

To see the effect of a change, save the figures before it, and compare after it:

.. code-block:: console

   $ bridle/scripts/reins/memory_report.py build --save before.json
   $ west build
   $ bridle/scripts/reins/memory_report.py build --base before.json

The names of the builds must be the same, so use the same folder.

What you can save
*****************

Each line is a build of the same app with one change.
The figures are the differences of the total, in bytes:

.. list-table::
   :header-rows: 1

   * - Change
     - RAM
     - Flash
   * - `Widgets that no app uses`_
     - -96
     - -66740
   * - `Color formats that nothing uses`_
     - 0
     - -46492
   * - `Widget memory`_ of 24 KB instead of 32 KB
     - -8192
     - 0
   * - `Draw buffer`_ of 5 % instead of 10 %
     - -5760
     - 0
   * - `Logging`_: off
     - -2128
     - -13900
   * - `Logging`_: minimal
     - -2128
     - -8888
   * - `Page pool`_ of 1 KB instead of 2 KB
     - -1024
     - 0
   * - `Status bar and launcher`_: no status bar
     - -240
     - -2364
   * - `Status bar and launcher`_: no launcher
     - 0
     - -2080
   * - `Status bar and launcher`_: neither of them
     - -240
     - -4596
   * - `Status bar and launcher`_: a status bar without a clock
     - -120
     - -1008

If the app uses ``zbus`` to :ref:`watch data <reins_data_updates>`, this costs 88 bytes of RAM and 1288 bytes of flash more, without the channels themselves.

Save flash
**********

Widgets that no app uses
========================

LVGL builds all of its widgets by default, and its theme uses them, so the linker keeps them.
Switch off those that you do not need in the :file:`prj.conf` of your product.
The app above only needs labels and buttons, so this is possible there:

.. code-block:: cfg

   CONFIG_LV_USE_THEME_SIMPLE=n
   CONFIG_LV_USE_THEME_MONO=n
   CONFIG_LV_USE_GRID=n
   CONFIG_LV_USE_ANIMIMG=n
   CONFIG_LV_USE_ARC=n
   CONFIG_LV_USE_ARCLABEL=n
   CONFIG_LV_USE_BAR=n
   CONFIG_LV_USE_BUTTONMATRIX=n
   CONFIG_LV_USE_CALENDAR=n
   CONFIG_LV_USE_CANVAS=n
   CONFIG_LV_USE_CHART=n
   CONFIG_LV_USE_CHECKBOX=n
   CONFIG_LV_USE_DROPDOWN=n
   CONFIG_LV_USE_IMAGEBUTTON=n
   CONFIG_LV_USE_KEYBOARD=n
   CONFIG_LV_USE_LED=n
   CONFIG_LV_USE_LINE=n
   CONFIG_LV_USE_LIST=n
   CONFIG_LV_USE_MENU=n
   CONFIG_LV_USE_MSGBOX=n
   CONFIG_LV_USE_ROLLER=n
   CONFIG_LV_USE_SCALE=n
   CONFIG_LV_USE_SLIDER=n
   CONFIG_LV_USE_SPAN=n
   CONFIG_LV_USE_SPINBOX=n
   CONFIG_LV_USE_SPINNER=n
   CONFIG_LV_USE_SWITCH=n
   CONFIG_LV_USE_TEXTAREA=n
   CONFIG_LV_USE_TABLE=n
   CONFIG_LV_USE_TABVIEW=n
   CONFIG_LV_USE_TILEVIEW=n
   CONFIG_LV_USE_WIN=n

If an app uses a widget that is off, it does not compile.
Then remove the line for this widget.

Color formats that nothing uses
===============================

LVGL can draw in many color formats.
The display needs one of them, usually RGB565.
Keep ``ARGB8888`` and ``A8`` as well, LVGL needs them for transparent parts.
Images of your product may need other formats.

.. code-block:: cfg

   CONFIG_LV_DRAW_SW_SUPPORT_RGB565_SWAPPED=n
   CONFIG_LV_DRAW_SW_SUPPORT_RGB565A8=n
   CONFIG_LV_DRAW_SW_SUPPORT_RGB888=n
   CONFIG_LV_DRAW_SW_SUPPORT_XRGB8888=n
   CONFIG_LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED=n
   CONFIG_LV_DRAW_SW_SUPPORT_L8=n
   CONFIG_LV_DRAW_SW_SUPPORT_AL88=n
   CONFIG_LV_DRAW_SW_SUPPORT_I1=n

With both lists together, the app needs 249000 bytes of flash instead of 362228.
Pictures of it in the simulator are exactly the same as without them.

Fonts
=====

Each size of a font needs flash: Montserrat with 14 pixels 13649 bytes, with 18 pixels 19030 bytes, and with 28 pixels 37301 bytes.
With German, Reins uses fonts with more letters instead, which need 14372, 20058 and 39268 bytes.
Use the same font for two :term:`roles <role>`, or fonts that only contain the characters you need, see :ref:`reins_change_the_look`.

Save RAM
********

Too little memory shows only at runtime.
So measure how much your product needs, open all pages while you do that, and leave a reserve.

Widget memory
=============

:kconfig:option:`CONFIG_LV_Z_MEM_POOL_SIZE` is the memory for everything that is on the display.
During a page change, the widgets of both pages are there at the same time.
A :term:`transition` needs a reserve of 2.5 KB on top of that, otherwise the page changes at once.

.. list-table:: Largest use of the 32768 bytes, in bytes
   :header-rows: 1

   * - App
     - 240 x 240, with keys
     - 240 x 320, with touch
   * - :ref:`reins_second_page`
     - 12284
     - 12912
   * - :ref:`reins-oven-sample`
     - 13736
     - 14620

To measure your product, enable :kconfig:option:`CONFIG_SYS_HEAP_RUNTIME_STATS` and call ``lvgl_heap_stats()`` from ``<lvgl_mem.h>``.
Do that on a 32-bit device, because the widgets are larger on a 64-bit PC.
If the memory is too small, a page usually does not open, and Reins writes an error to the log.

Draw buffer
===========

LVGL draws the display in strips.
:kconfig:option:`CONFIG_LV_Z_VDB_SIZE` is the size of such a strip, in percent of the display.
With a smaller one, LVGL needs more steps for the same picture.
The blur behind dialogs needs a buffer for the whole display, see :ref:`reins_dialog_effects`.

Stacks
======

Enable :kconfig:option:`CONFIG_THREAD_ANALYZER` and :kconfig:option:`CONFIG_THREAD_ANALYZER_AUTO`.
Then the log tells regularly how much each thread has used so far.

.. list-table:: Largest use in the oven sample with touch, in bytes
   :header-rows: 1

   * - Thread
     - Used
     - Size
     - Option
   * - ``lvgl``, which runs all pages
     - 5220
     - 8192
     - :kconfig:option:`CONFIG_LV_Z_LVGL_WORKQUEUE_STACK_SIZE`
   * - ``main``, which also starts LVGL and Reins
     - 1080
     - 2048
     - :kconfig:option:`CONFIG_MAIN_STACK_SIZE`
   * - ``logging``
     - 560
     - 768
     - :kconfig:option:`CONFIG_LOG_PROCESS_THREAD_STACK_SIZE`
   * - ``sysworkq``
     - 400
     - 1024
     - :kconfig:option:`CONFIG_SYSTEM_WORKQUEUE_STACK_SIZE`
   * - ``input``
     - 268
     - 1024
     - :kconfig:option:`CONFIG_INPUT_THREAD_STACK_SIZE`

These figures do not include the drivers of a real display.
A stack that is too small overwrites other memory, and the device behaves strangely.
Enable :kconfig:option:`CONFIG_STACK_SENTINEL` during the development to find that.

Page pool
=========

:kconfig:option:`CONFIG_REINS_PAGE_POOL_SIZE` is the memory for the :term:`page states <page state>`.
It needs to be as large as the largest one.
If it is large enough for the old and the new page together, the old page can stay until the new one is there.

The largest page of the oven sample needs 288 bytes, because it keeps the points of a curve.
The pages of the lessons need 8 bytes each.
A page state that does not fit does not compile, so you can simply try a smaller size.

Save both
*********

Logging
=======

With ``CONFIG_LOG_MODE_MINIMAL=y`` you still see the messages, but without time and module.
``CONFIG_LOG=n`` removes them all, also the errors.

Status bar and launcher
=======================

A product with a single app does not need the :term:`launcher`:

.. code-block:: cfg

   CONFIG_REINS_APP_LAUNCHER=n
   CONFIG_REINS_HOME="bake"

``CONFIG_REINS_STATUS_BAR_NONE=y`` removes the :term:`status bar`.
On a device with touch only, the pages then need a way home of their own.
``CONFIG_REINS_STATUS_CLOCK=n`` only removes the clock.

Keep it small
*************

Without arguments, the script builds two samples for the RP2040, each with two displays:

.. code-block:: console

   $ bridle/scripts/reins/memory_report.py

It fails if the app above needs more than 96 KB of RAM or 640 KB of flash.
These limits are at the beginning of the script.
CI does the same for each pull request that changes Reins, and shows the difference in the summary of the job.

.. rubric:: How the figures were measured

The sizes of RAM and flash come from builds for ``rpi_pico/rp2040/bbe`` with the shield ``waveshare_pico_lcd_1_3``.
The use of widget memory and stacks was measured in QEMU, with code for the same processor core, a Cortex-M0+, and a display that does not show anything.
A program opened all pages and pressed keys or touched the display.
