.. _reins_first_app:

Your first app
##############

**An app registers itself, and has at least one page.**
In this lesson you write an app that shows its name on the display.

.. admonition:: Prerequisites

   A workspace with |BRIDLE| and a PC with SDL2, see :ref:`reins_tutorials`.

Create the application
**********************

It is a normal Zephyr application.
Create a folder :file:`bake` in your workspace, next to :file:`bridle`, with this :file:`CMakeLists.txt`:

.. literalinclude:: ../../../samples/reins/tutorials/first_app/CMakeLists.txt
   :language: cmake
   :start-at: cmake_minimum_required

The file :file:`prj.conf` enables the display, LVGL and Reins:

.. literalinclude:: ../../../samples/reins/tutorials/first_app/prj.conf
   :language: cfg
   :start-at: CONFIG_DISPLAY
   :end-at: CONFIG_REINS_HOME

:kconfig:option:`CONFIG_REINS_HOME` selects the :term:`home page`, the one that opens at startup.
``bake`` is the name of the app that you write now.

Write the app
*************

Create the file :file:`src/bake.c`.
It begins with the header files, and with a text that the user sees:

.. literalinclude:: ../../../samples/reins/tutorials/first_app/src/bake.c
   :language: c
   :start-at: #include <errno.h>
   :end-before: static int main_open

A page needs a function that creates its content.
Reins calls it when the page opens:

.. literalinclude:: ../../../samples/reins/tutorials/first_app/src/bake.c
   :language: c
   :start-at: static int main_open
   :end-before: REINS_APP_DEFINE

:c:func:`reins_lvgl_container` returns the :term:`container`, the part of the display that belongs to the page.
Everything the page draws goes in there.
Here it is a label, a widget of LVGL that shows a text.

If there is no memory left for the label, the function returns an error, and the page does not open.

At the end of the file, two macros register the app and its page:

.. literalinclude:: ../../../samples/reins/tutorials/first_app/src/bake.c
   :language: c
   :start-at: REINS_APP_DEFINE

The app is called ``bake``, and its page ``main``.
Together they are the full name of the page, ``bake/main``.
The third parameter of :c:macro:`REINS_PAGE_DEFINE` is the title of the page.
The third parameter of :c:macro:`REINS_APP_DEFINE` says which page opens when somebody only names the app, as :file:`prj.conf` does.

``struct reins_no_state`` means that neither of them has to remember anything yet.

There is no ``main()``, and you do not have to add the app to a list.
Reins finds it when the device starts.

Run it
******

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -t run bake

A window opens and shows :guilabel:`Bake` in the middle.
The line above is the :term:`status bar`.
Reins shows it on every page, with the title of the page and a clock.
Nobody has told the device the time yet, so the clock shows ``--:--``.

In the terminal, the log tells which page is open:

.. code-block:: none

   <inf> reins_lvgl: LVGL backend initialized, display sdl_dc, 320 x 240
   <inf> reins: Started: bake/main

Press :kbd:`Ctrl+C` in the terminal to stop.

If the window stays empty, look for errors in the log.
:ref:`reins_configuration_errors` explains the messages.

Next
****

The page only shows a text.
In :ref:`reins_draw_page`, it gets buttons and reacts to them.
