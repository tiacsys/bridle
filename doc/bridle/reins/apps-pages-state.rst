.. _reins_apps_pages_state:

Apps, pages and state
#####################

Reins keeps only what is visible in memory.
This page explains how that works, and what it means for your app.

Pages come and go
*****************

A page is open only while it is visible.
When the user leaves it, Reins closes it and deletes everything that it has drawn.
When the user comes back, it opens again from scratch.

This may look wasteful, but memory is the scarcest resource on a small device, and most of it is needed for the elements on the display.
With this rule, the largest page decides how much memory is needed, and not the number of pages.

What remains of a closed page is a short entry on the :term:`back stack`: its name, its arguments and the position of the focus.
That is enough to open it again as the user has left it.

Where to keep what
******************

.. list-table::
   :header-rows: 1

   * - What
     - Where
     - How long
   * - Something that only the visible page needs, such as a pointer to a label
     - :term:`page state`
     - until the page closes
   * - What the page is about, such as the number of a recipe
     - arguments
     - as long as the user can go back to the page
   * - What the user has entered, but not confirmed yet
     - :term:`app state`
     - until the device restarts
   * - Everything that matters without a display, such as the target temperature
     - a :term:`service` outside the app
     - the service decides

If you are not sure whether something belongs into a service, ask what happens if the device has no display.
An oven still has to switch off when the time is over.
:ref:`reins_presentation_only` tells more about this.

.. _reins_app_state:

Use the app state in several files
**********************************

A page receives the :term:`app state` as ``ctx->app_state``, a pointer without a type.
If the pages of an app are in several files, declare the type once in a header of the app:

.. literalinclude:: ../../../tests/subsys/reins/external_app/include/garage/garage.h
   :language: c
   :start-at: /** What all pages
   :end-at: REINS_APP_DECLARE

Each page then gets the state with its type from :c:macro:`REINS_APP_STATE`:

.. literalinclude:: ../../../tests/subsys/reins/external_app/light_switch.c
   :language: c
   :start-at: static int light_open
   :end-before: REINS_PAGE_DEFINE

Include the header also in the file with :c:macro:`REINS_APP_DEFINE`, so that the compiler can compare the types.
This is what happens after a mistake:

.. list-table::
   :header-rows: 1

   * - Mistake
     - Result
   * - :c:macro:`REINS_APP_DECLARE` and :c:macro:`REINS_APP_DEFINE` have different types
     - The app does not compile.
   * - A page in another file uses :c:macro:`REINS_APP_STATE`, but there is no :c:macro:`REINS_APP_DECLARE`
     - The page does not compile.
   * - The file with :c:macro:`REINS_APP_DEFINE` does not include the header
     - The app compiles, but nothing compares the types.
   * - A page asks for the state of another app
     - With :kconfig:option:`CONFIG_ASSERT`, an assertion fails when the code runs.
       Without it, the page gets a pointer of the wrong type.

An app in a single file does not need :c:macro:`REINS_APP_DECLARE`.
Below :c:macro:`REINS_APP_DEFINE`, it can use :c:macro:`REINS_APP_STATE`, and everywhere ``ctx->app_state``.

.. _reins_app_init:

Start values
============

The app state is zero after a restart.
If your app needs other values, set them in its ``init`` callback:

.. literalinclude:: ../../../tests/subsys/reins/external_app/garage.c
   :language: c
   :start-at: static void garage_init
   :end-before: REINS_PAGE_DEFINE

Reins starts in this order, all of it on the :term:`UI thread`:

#. the :term:`startup handlers <startup handler>` of the product
#. loading the :term:`settings <setting>` of Reins, such as the language
#. ``init`` of all apps, once and in no defined order
#. the :term:`home page` opens

So no page can see the state without its start values, not even the :term:`launcher`.
If Reins stays off, for example because of a :ref:`configuration error <reins_configuration_errors>`, ``init`` does not run.

Reins does not load the settings of your app.
If the app stores values in Zephyr's settings, load them in ``init`` with ``settings_load_subtree()``.

Like the callbacks of a page, ``init`` must not wait for anything, see :ref:`reins_ui_thread`.

A page change step by step
**************************

:c:func:`reins_open` and its relatives only store a request, and the last one wins.
The change happens later on the :term:`UI thread`, after the running callback.
So a callback can open another page and still use its own state until it returns.

Usually the new page opens before the old one closes:

#. ``open`` of the new page
#. ``update`` of the new page, once for each channel that it :term:`watches <watch>`
#. the new page becomes visible, at once or with a :term:`transition`
#. ``close`` of the old page
#. Reins deletes what the old page has drawn, and its state

The old page does not get any more updates from the start of this list on.

For a short time, both pages exist.
They share the memory of :kconfig:option:`CONFIG_REINS_PAGE_POOL_SIZE`, one from each end.
If both do not fit, or the backend has no memory for a second page, the old page closes first.

.. important::

   Do not rely on one of the two orders.
   If two pages of an app use the same thing, for example a sensor that only one of them can start, leave it to a service.

Page changes with a transition
==============================

With a :term:`transition`, the user sees how one page moves over the other.
The order of the steps stays the same, but the third one takes time, usually 200 ms.
Your app has to know this:

* Reins calls ``close`` of the old page after the transition.
  Until then, both page states and the widgets of both pages exist.
  Timers of the old page still run, too.
* Only the new page gets updates.
* The new page gets actions after the transition.
  Reins keeps the actions that come earlier.
* Touch has no effect during the transition.
  A finger that is still on the display has to touch again.
* If your code asks for another page during the transition, the request waits until the old page is closed.
  If there are several requests, the last one wins.

There is no transition in these cases:

* The home page opens after the start of the device.
* The two pages do not fit into memory together.
* The display is off.
* Another page than the requested one opens because of an error.

A new page moves in from the right.
If the user goes back or home, the old page moves out to the right.
The product selects the transition, see :ref:`reins_select_transition`.

If a page does not open
***********************

``open`` can fail, for example because there is not enough memory.
It then returns an error and has to release what it has acquired itself, because Reins does not call ``close``.
Reins takes the first of these steps that works:

#. The old page stays open, or opens again if it is already closed.
   It then gets one ``update`` for each channel that it watches, because it may have missed something.
#. The home page opens.
#. Reins gives up, in the way that the product has selected:

   * :kconfig:option:`CONFIG_REINS_HOME_FAILURE_OFF`: only Reins switches off, and the rest of the firmware keeps running.
     This is the default, because a problem with the display should not stop the actual work of the device.
   * :kconfig:option:`CONFIG_REINS_HOME_FAILURE_PANIC`: the system stops with a fatal error.
     Select this if the device is useless without its display, and restart it in your own handler, see :external+zephyr:ref:`fatal`.

Keep the home page simple, so that it always opens.

.. _reins_back_and_home:

Back and home
*************

Back returns to the page that has opened the current one.

A page can also be opened directly, while the home page is visible.
For example, a :term:`service` opens ``oven/timer`` when the baking time is over.
Then no page of the app is on the back stack.
In this case, back opens the default page of the app, here ``oven/main``, and from there back leads to the home page.
So the user stays in the app and can see what else it offers.

.. list-table::
   :header-rows: 1

   * - The current page was opened
     - Back leads to
   * - by another page
     - that page
   * - directly, or from the home page
     - the default page of its app
   * - directly, or from the home page, and it is the default page
     - the home page

The default page opens without arguments.
If it does not open, the home page opens.
A page also counts as opened directly if :c:func:`reins_replace` has put it in the place of the home page, or in the place of a page on top of it.

If you do not want this, enable :kconfig:option:`CONFIG_REINS_BACK_TO_OPENER`.
Then back always returns to the page that was visible before, also if this is the home page.

When the user presses back, Reins asks the page first.
Its ``action`` callback can handle :c:macro:`REINS_ACTION_BACK` itself, for example to ask whether to discard an entry.
To leave the page after that, it calls :c:func:`reins_back`, which does not ask again.

A page is never asked about home.
So there is always a way out, even if a page has an error.

The back stack has room for :kconfig:option:`CONFIG_REINS_BACK_STACK_SIZE` pages.
If there are more, Reins forgets the oldest one.
The next page then counts as opened directly.
The home page does not count, it is always at the end.
