.. _reins_second_page:

A second page
#############

**What has to survive a page change belongs into the app state.**
In this lesson, the app gets a second page for the baking time.

.. admonition:: Prerequisites

   The app from :ref:`reins_draw_page`.

Move the values into the app state
**********************************

Only one page is open at a time.
When the user opens the second page, the first one closes, and its :term:`page state` is gone.
With the code of the last lesson, the temperature would be 180 °C again after every page change.

The :term:`app state` exists all the time, and all pages of the app share it.
So the values move there, and the page states only keep what is on the display:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake.c
   :language: c
   :start-at: /* App state
   :end-before: REINS_TEXT_DEFINE

At startup, everything in the app state is zero.
The first page that opens sets the defaults:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake.c
   :language: c
   :start-at: /* Both pages call this
   :end-before: static lv_obj_t *add_value

The new page needs a title and some limits, too:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake.c
   :language: c
   :start-at: REINS_TEXT_DEFINE
   :end-before: /* Both pages call this

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake.c
   :language: c
   :start-at: #define DEFAULT_TARGET
   :end-before: /* App state

Open the new page
*****************

A button :guilabel:`Time` on the main page opens it:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake.c
   :language: c
   :start-at: static void open_time
   :end-before: static int main_open

:c:func:`reins_open` only makes a request.
The page changes after your function has returned.

Both pages show a large value in the same place, so a function creates it:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake.c
   :language: c
   :start-at: static lv_obj_t *add_value
   :end-before: static lv_obj_t *add_button

``add_button()`` stays as it is.
The functions of the main page now use the app state:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake.c
   :language: c
   :start-at: static void change_target
   :end-before: static void colder

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake.c
   :language: c
   :start-at: static int main_open
   :end-before: static void change_minutes

Write the new page
******************

It works like the first one, but with minutes:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake.c
   :language: c
   :start-at: static void change_minutes
   :end-before: REINS_APP_DEFINE

:c:func:`reins_back` returns to the page from which the user came.

The calls of :c:func:`reins_lvgl_set_id` have no effect on what the user sees.
They give names to some elements, so that a test can find them, see :ref:`reins_test_workflow`.

At the end of the file, register the page, and give the app the type of its state:

.. literalinclude:: ../../../samples/reins/tutorials/second_page/src/bake.c
   :language: c
   :start-at: REINS_APP_DEFINE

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

You now know the most important parts of Reins.
From here, you can go on with:

* the sample :ref:`reins-oven-sample`, in which a service does the work and the app shows live values
* :ref:`reins_map_buttons`, to use the buttons or the knob of a real device
* :ref:`reins_apps_pages_state`, to learn more about page changes and where to keep which data
