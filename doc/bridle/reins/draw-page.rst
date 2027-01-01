.. _reins_draw_page:

Drawing a page
##############

**A page keeps what it needs in its page state.**
In this lesson, two buttons change a temperature.

.. admonition:: Prerequisites

   The app from :ref:`reins_first_app`.

Give the page a state
*********************

When the user presses a button, the page has to find the label again to change its text.
It also has to know the current temperature.
Both belong into the :term:`page state`, a structure of your own:

.. literalinclude:: ../../../samples/reins/tutorials/draw_page/src/bake.c
   :language: c
   :start-at: /* Page state
   :end-before: REINS_TEXT_DEFINE

Reins provides the memory for it, but only while the page is open.
Tell it the type in the last line of :file:`src/bake.c`, instead of ``struct reins_no_state``:

.. literalinclude:: ../../../samples/reins/tutorials/draw_page/src/bake.c
   :language: c
   :start-at: REINS_PAGE_DEFINE

Replace the beginning of the file, up to the page state.
The page now writes to the log, too, and the limits have names:

.. literalinclude:: ../../../samples/reins/tutorials/draw_page/src/bake.c
   :language: c
   :start-at: #include <errno.h>
   :end-before: /* Page state

Add a button
************

A button of LVGL is empty, its text is a label inside it.
The page needs two of them, so write a function for that:

.. literalinclude:: ../../../samples/reins/tutorials/draw_page/src/bake.c
   :language: c
   :start-at: static lv_obj_t *add_button
   :end-before: static void change_target

LVGL calls ``clicked`` when the user presses the button, and passes ``data`` on.

React to the buttons
********************

For both buttons, ``data`` is the page state:

.. literalinclude:: ../../../samples/reins/tutorials/draw_page/src/bake.c
   :language: c
   :start-at: static void change_target
   :end-before: static int main_open

All of this runs on the same thread, one after the other.
So you do not need a lock, but the functions must not wait for anything.
:ref:`reins_ui_thread` explains why.

Draw the page
*************

Now replace ``main_open()``:

.. literalinclude:: ../../../samples/reins/tutorials/draw_page/src/bake.c
   :language: c
   :start-at: static int main_open
   :end-before: REINS_APP_DEFINE

``ctx->state`` is the page state.
Everything in it is zero when the page opens.

The page does not select a color or a font directly.
It asks for the :term:`role`, for example the large font.
The :term:`theme` decides what that is, so your page fits to every product.

The page does not have to delete anything.
When it closes, Reins deletes the container with all widgets.

Run it
******

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bake

Use the left mouse button as a finger.
The keyboard works as well: the arrow keys select a button, and :kbd:`Enter` presses it.
You did not have to do anything for that.

After two clicks on :guilabel:`+10`, the display shows 200 °C, and the log says:

.. code-block:: none

   <inf> reins: Started: bake/main
   <inf> bake: Target 190 °C
   <inf> bake: Target 200 °C

Next
****

The temperature is gone as soon as the page closes.
You do not notice that yet, because there is only one page.
:ref:`reins_second_page` changes that.
