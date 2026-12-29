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
   At the moment it finds the apps of an image, and opens and closes their pages.
   It does not show anything on a display yet, because the only :term:`backend` so far is the :ref:`dummy backend for tests <reins_test_without_display>`.

Your first app
**************

This app has one page.
It is called ``bake``, and the full name of its page is ``bake/main``.

.. code-block:: c

   #include <bridle/reins/reins.h>

   struct bake_state {
           int target;
   };

   struct bake_main_state {
           int shown;
   };

   REINS_TEXT_DEFINE(bake_title, "Bake");

   static int bake_main_open(struct reins_page_context *ctx)
   {
           const struct bake_state *bake = ctx->app_state;
           struct bake_main_state *state = ctx->state;

           state->shown = bake->target;

           return 0;
   }

   REINS_APP_DEFINE(bake, &bake_title, "main", struct bake_state,
                    .order = CONFIG_BAKE_ORDER,
                    .hidden = IS_ENABLED(CONFIG_BAKE_HIDDEN));

   REINS_PAGE_DEFINE(bake, main, &bake_title, struct bake_main_state,
                     .open = bake_main_open);

The Kconfig options of the app come from a template:

.. code-block:: kconfig

   app := BAKE
   app-str := Bake
   source "$(ZEPHYR_BRIDLE_MODULE_DIR)/subsys/reins/Kconfig.template.app"

It defines ``CONFIG_BAKE`` as the switch of the app, its position in the launcher, an option to hide it there, and its log level.
Use the switch in :file:`CMakeLists.txt` to compile the app only when it is enabled.

The product enables Reins and selects the :term:`home page` in its :file:`prj.conf`:

.. code-block:: cfg

   CONFIG_REINS=y
   CONFIG_REINS_HOME="bake"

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

.. _reins_configuration_errors:

If the configuration has an error
*********************************

Two apps with the same name, two pages of an app with the same name, and a page without its app do not link.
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

   reins/test-without-display

Explanation
***********

.. toctree::
   :maxdepth: 1

   reins/apps-pages-state

Reference
*********

The :ref:`API reference <reins_api>` describes all macros and functions.

.. toctree::
   :maxdepth: 1

   reins/glossary
