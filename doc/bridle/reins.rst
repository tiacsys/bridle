.. _reins:

Reins
#####

Reins is a small GUI environment for devices with a display.
It does for Zephyr what a desktop environment does for a PC: it knows which apps exist, and it manages their pages.
Everything is configured at build time, so it also fits on small devices.

A product consists of :term:`apps <app>`, and each app of one or more :term:`pages <page>`.
Apps can come from |BRIDLE|, from the product or from any other Zephyr module.
They register themselves, so nobody has to maintain a list of them.

.. warning::

   Reins is experimental and still incomplete.
   At the moment it shows the pages of the apps on a display, and you can operate them by touch, buttons, keypad, knob or joystick.
   There is no launcher and no status bar yet.

Tutorials
*********

If Reins is new to you, start here.

.. toctree::
   :maxdepth: 2

   reins/tutorials

App state and page state
************************

Both are structures of your own, and Reins provides the memory for them:

* The :term:`app state` exists all the time.
  Use it for what has to survive a page change, such as a value that the user has entered.
* The :term:`page state` exists only while the page is open.
  All pages share the memory for it, :kconfig:option:`CONFIG_REINS_PAGE_POOL_SIZE`.
  A page whose state is larger than that does not compile.

If you do not need one of them, use ``struct reins_no_state`` as its type.

:ref:`reins_apps_pages_state` explains when pages open and close, and what that means for their state.

Going to another page
*********************

Every thread can ask for another page:

.. code-block:: c

   struct bake_timer_args args = {.minutes = 20};

   reins_open("bake/timer", &args, sizeof(args));

Reins copies the arguments, and the page finds them in ``ctx->args``.
They can have up to :kconfig:option:`CONFIG_REINS_ARGS_SIZE` bytes.

* :c:func:`reins_open` keeps the current page on the :term:`back stack`.
* :c:func:`reins_replace` does not, for example for the steps of an assistant.
* :c:func:`reins_back` returns to the previous page.
* :c:func:`reins_home` returns to the home page and clears the back stack.

Input devices
*************

Touch works by itself.
For buttons, keypads, knobs and joysticks, the devicetree says what they mean, for example back or home:

.. code-block:: devicetree

   reins-actions {
           compatible = "bridle,reins-actions";
           input = <&gpio_keys>;
           key-codes = <INPUT_KEY_A>;
           key-actions = <REINS_ACTION_HOME>;
   };

:ref:`reins_map_buttons` shows all steps, and :ref:`reins_input_and_actions` explains how a page can react to them.

.. _reins_configuration_errors:

If the configuration has an error
*********************************

Two apps with the same name, two pages of an app with the same name, two actions with the same name, and a page without its app do not link.
The message of the linker contains the name, for example ``multiple definition of `_reins_app_bake'``.

Reins checks the rest when the device starts.
If it finds an error, it stays off and the rest of the firmware keeps running.
The log lists all errors:

.. list-table::
   :header-rows: 1

   * - Message
     - Solution
   * - ``CONFIG_REINS_HOME is not set``
     - Select a home page.
   * - ``Home page bake/start does not exist``
     - Correct :kconfig:option:`CONFIG_REINS_HOME`, or enable the app that the page belongs to.
   * - ``Default page bake/start does not exist``
     - Correct the third parameter of :c:macro:`REINS_APP_DEFINE`, or define the page.
   * - ``Page bake/main has no open callback``
     - Add ``.open`` to :c:macro:`REINS_PAGE_DEFINE`.
   * - ``Actions door and light have the same code 0x1000``
     - Give one of them another number, see :c:macro:`REINS_ACTION_DEFINE`.

Running code before the home page opens
***************************************

A product can define a :term:`startup handler` with :c:macro:`REINS_STARTUP_DEFINE`.
It runs once, when the check of the configuration has found no errors.
If the handler returns an error, Reins writes it to the log and continues.
If it calls :c:func:`reins_open`, that page opens on top of the home page.

How-to guides
*************

.. toctree::
   :maxdepth: 1

   reins/change-the-look
   reins/map-buttons
   reins/test-without-display

Explanation
***********

.. toctree::
   :maxdepth: 1

   reins/apps-pages-state
   reins/input-and-actions
   reins/ui-thread

Reference
*********

The :ref:`API reference <reins_api>` describes all macros and functions.

.. toctree::
   :maxdepth: 1

   reins/glossary
