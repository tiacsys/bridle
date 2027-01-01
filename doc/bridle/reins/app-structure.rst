.. _reins_app_structure:

How to structure an app
#######################

An app with live data has two jobs.
It decides what to show, and it draws that.
This page compares three ways to divide this code.
For the comparison, we wrote the same app three times.

The app is Monitor from the :ref:`oven sample <reins-oven-sample>`.
It shows a temperature, what the heater does, and a curve of the last minute.
All three versions showed the same pixels, and passed the same tests and :ref:`stories <reins_test_workflow>`.
The sample contains the version with a presenter.

.. _reins_app_structure_recommendation:

Recommendation
**************

Start with one file.
It is the shortest version, and our trial change needed the fewest lines there.

Move the decisions into a presenter (MVP) when you want to test them without a display, for example because they have several cases.
Of the two versions with separate parts, MVP needs less memory, and its test does not need LVGL.
The effort for a change is almost the same in both, so it does not decide.

The three versions
******************

The model is the same in all of them: the heater, a :term:`service` that publishes its status on a ``zbus`` channel.
Reins calls ``update`` of the page on the :term:`UI thread`, see :ref:`reins_data_updates`.

One file
   ``update`` compares the new status with the old one, and changes the widgets.

   Monitor does not exist in this version any more.
   The main page of the oven has the same structure: :bridle_file:`samples/reins/oven/src/pages/main.c`

Model, view and presenter (MVP)
   ``update`` passes the status to the presenter.
   The presenter decides what to show, and calls functions of the view, for example to show a text or to extend the curve.
   It does not know LVGL.
   A test defines the same functions and records the calls, see :bridle_file:`tests/subsys/reins/oven_logic/src/monitor_presenter.c`.

   Code: :bridle_file:`samples/reins/oven/src/pages/monitor_presenter.c` and :bridle_file:`samples/reins/oven/src/pages/monitor.c`

Model, view and view model (MVVM)
   ``update`` passes the status to the view model, which stores what to show in subjects of LVGL.
   The widgets observe the subjects, and LVGL tells them about each change.
   The view model does not know the view.

This is how the presenter handles a new status:

.. literalinclude:: ../../../samples/reins/oven/src/pages/monitor_presenter.c
   :language: c
   :start-at: void monitor_presenter_update

The numbers
***********

.. list-table::
   :header-rows: 1
   :widths: 40 20 20 20

   * -
     - One file
     - MVP
     - MVVM
   * - Files
     - 1
     - 3
     - 3
   * - Lines of code
     - 152
     - 204
     - 220
   * - Flash, compared with one file
     -
     - +72 bytes
     - +1648 bytes
   * - Static RAM, compared with one file
     -
     - 0
     - 0
   * - :term:`Page state`
     - 280 bytes
     - 288 bytes
     - 288 bytes
   * - Widget memory of the page
     - 2168 bytes
     - 2168 bytes
     - 2456 bytes
   * - Test of the decisions needs
     - LVGL and a simulated display
     - neither of them
     - LVGL, but no display
   * - Build this test
     - 18 s
     - 8 s
     - 16 s
   * - Run this test
     - 2.6 s
     - less than 0.01 s
     - less than 0.01 s

How they were measured:

* Lines of code are without comments and empty lines.
* Flash and static RAM are from the oven sample on a Raspberry Pi Pico with the :ref:`waveshare_pico_lcd_1_3`.
* Page state and widget memory are from a 32-bit Arm processor in QEMU, with a display of 240 x 240 pixels that does not show anything.
* The times are from a PC, without a compiler cache.
  For one file, it is the test suite of the whole oven sample, because the decisions have no test of their own.

Of the 1648 bytes for MVVM, 1456 are code of LVGL for the subjects.
:kconfig:option:`CONFIG_LV_USE_OBSERVER` is on by default.
As long as no app uses subjects, it costs 24 bytes of flash and 16 bytes of RAM.

A small change
**************

As a trial, each version got another label with the temperature in °F:

.. list-table::
   :header-rows: 1
   :widths: 40 20 20 20

   * -
     - One file
     - MVP
     - MVVM
   * - Files of the app
     - 1
     - 3
     - 3
   * - Lines added to the app
     - 10
     - 19
     - 23
   * - Lines added to the test of the decisions
     -
     - 7
     - 1

What was difficult with subjects
********************************

* **The curve does not fit into a subject.**
  A subject holds one number, text or pointer.
  So the view model kept the 61 points in an array, and a subject with the time of the newest point told the view to draw again.
  With each new point, the view model moved 240 bytes.
* **LVGL does not compare pointers.**
  It tells the widgets about each pointer that is set, also if it is the same one.
  The view model compared the state of the heater itself, otherwise the label would have changed five times per second.
* **A label cannot be bound to a text that follows the language.**
  The view needed a function of its own that calls :c:func:`reins_lvgl_set_text`.
* **Subjects need widget memory, and somebody has to delete them.**
  LVGL still has functions for subjects in the page state, but they are deprecated.
  So the page needed a ``close``, and had to delete the subjects if ``open`` failed.
