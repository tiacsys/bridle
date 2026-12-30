.. _reins_second_page:

A second page
#############

**What has to survive a page change belongs into the app state.**
In this lesson, the app gets a second page for the baking time, and each page gets a file of its own.

.. admonition:: Prerequisites

   The app from :ref:`reins_draw_page`.

Create a file for the app
*************************

Only one page is open at a time.
When the user opens the second page, the first one closes, and its :term:`page state` is gone.
With the code of the last lesson, the temperature would be 180 °C again after every page change.

The :term:`app state` exists all the time, and all pages of the app share it.
So the values move there.
Create the file :file:`src/bake_app.h` with everything that both pages need:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake_app.h
   :language: c
   :start-at: #ifndef BAKE_APP_H_

:c:macro:`REINS_APP_DECLARE` tells the pages the type of the app state.

The file :file:`src/bake_app.c` begins with the limits, the start values and the two titles:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake_app.c
   :language: c
   :start-at: #include <zephyr/logging/log.h>
   :end-before: void bake_change_target

Two functions change the values:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake_app.c
   :language: c
   :start-at: void bake_change_target
   :end-before: lv_obj_t *bake_add_value

Both pages show a large value in the same place, so a function creates it:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake_app.c
   :language: c
   :start-at: lv_obj_t *bake_add_value
   :end-before: lv_obj_t *bake_add_button

Move ``add_button()`` from :file:`src/bake.c` to this file.
It is not ``static`` any more, and gets the name ``bake_add_button()``.
It also takes a text of Reins now, instead of a string:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake_app.c
   :language: c
   :start-at: lv_obj_t *bake_add_button
   :end-before: static void bake_init

With :c:func:`reins_lvgl_set_text`, the button follows the language of the user, also while its page is open.

At the end of the file, register the app with the type of its state:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake_app.c
   :language: c
   :start-at: static void bake_init

Reins calls ``bake_init()`` once, before the first page opens.

Move the main page
******************

What remains in :file:`src/bake.c` is the main page.
Move this file to :file:`src/pages/main.c`, and replace the beginning, up to ``colder()``:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/pages/main.c
   :language: c
   :start-at: #include <errno.h>
   :end-before: static void colder

The page state now only keeps what the page needs for its display.

A new button :guilabel:`Time` opens the second page.
Add its function below ``hotter()``:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/pages/main.c
   :language: c
   :start-at: static void open_time
   :end-before: static int main_open

:c:func:`reins_open` only makes a request.
The page changes after your function has returned.

Replace the rest of the file, from ``main_open()`` on.
The function now gets the app state with :c:macro:`REINS_APP_STATE`, and adds the button.
The last line registers the page, and :c:macro:`REINS_APP_DEFINE` is not here any more:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/pages/main.c
   :language: c
   :start-at: static int main_open

The calls of :c:func:`reins_lvgl_set_id` have no effect on what the user sees.
They give names to some elements, so that a test can find them, see :ref:`reins_test_workflow`.

Name the two files in :file:`CMakeLists.txt`, instead of :file:`src/bake.c`.
The last line lets the pages find :file:`bake_app.h`:

.. code-block:: cmake

   target_sources(app PRIVATE
     src/bake_app.c
     src/pages/main.c
     )
   target_include_directories(app PRIVATE src)

Build and run the app:

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bake

The temperature works as before.
The button :guilabel:`Time` does nothing yet, because its page does not exist.

Write the new page
******************

Create the file :file:`src/pages/time.c`.
The page works like the first one, but with minutes:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/pages/time.c
   :language: c
   :start-at: #include <errno.h>

:c:func:`reins_back` returns to the page from which the user came.

Add the file to :file:`CMakeLists.txt`:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/CMakeLists.txt
   :language: cmake
   :start-at: target_sources

The app now has one file for each page, and one for what they share.
:ref:`reins_app_structure` explains why.

Run it
******

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bake

Set the temperature, open :guilabel:`Time`, change the time and go back.
:kbd:`Esc` does the same as :guilabel:`Back`.
The status bar now has a house in front of the title.
Reins has added it, because this is not the home page: a click on it leads there.
The temperature is still there, and so is the time if you open the page again:

.. code-block:: none

   <inf> reins: Started: bake/main
   <inf> bake: Target 190 °C
   <inf> bake: Target 200 °C
   <inf> reins: Open: bake/time
   <inf> bake: Baking time 35 min
   <inf> bake: Baking time 40 min
   <inf> bake: Baking time 45 min
   <inf> reins: Home: bake/main
   <inf> reins: Open: bake/time

Next
****

The oven only has a target temperature so far, but does not heat up.
In :ref:`reins_live_data`, a heater does the work, and the page shows how the temperature rises.
