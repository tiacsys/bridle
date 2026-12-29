.. _reins_presentation_only:

Why apps are presentation only
##############################

An app shows data and passes on what the user wants.
It does not do the actual work of the device, because that belongs in a :term:`service`.
This page explains why, and how the values come from a service to a page.

The work goes on without a page
*******************************

A page only exists while it is visible.
When the user leaves it, Reins closes it and frees its memory, see :ref:`reins_apps_pages_state`.

An oven that controls its temperature in a page would stop doing that as soon as the user opens another page.
So the control loop has to be somewhere else, and there it does not depend on the user, on the display or on Reins.

The separation helps in other ways, too:

* You can test the service without a display, and the page without a heater.
* Several pages, the :term:`status bar` and a remote control can show the same value, and nobody has to know about the others.
* If Reins switches off after an error, the device still works.
* A slow display does not disturb the control loop.

Three ways between an app and a service
***************************************

.. list-table::
   :header-rows: 1

   * - Direction
     - Way
   * - The user wants something, for example another target temperature.
     - The page calls a function of the service, or publishes a message.
   * - The page needs a value once.
     - The page asks the service in ``open``.
   * - A value changes while the page is open.
     - The service publishes it on a ``zbus`` channel, and the page watches the channel.

In all three, the app knows the service, but the service does not know the app.
:external+zephyr:ref:`zbus` is the message bus of Zephyr.
A channel keeps its latest value, so a page that opens later can still read it.

Why the page reads the value itself
***********************************

A service publishes a value in its own thread, or even in an interrupt.
A page must not be touched there, because only the :term:`UI thread` may do that.
So Reins divides the work:

#. The service publishes a value.
   Reins only notes that the channel has changed, and wakes up the UI thread.
#. Later, the UI thread calls ``update`` of the page, and the page reads the value from the channel.

This has consequences that are good to know:

* **The service never waits for the display.**
  It does not matter how long drawing takes.
* **A page can miss values, but never the last one.**
  If a sensor publishes 100 values per second and the display is slower, several changes lead to one ``update``.
  The user could not read the values in between anyway.
* **A page that is closed is never updated.**
  ``update`` and ``close`` run on the same thread, so one of them is always finished before the other one starts.

If you need every single value, for example for a complete history, collect them in the service.

:ref:`reins_data_updates` contains the exact rules, and the tutorial :ref:`reins_live_data` shows how to use them.
:ref:`reins_app_structure` compares ways to divide the code of an app.
