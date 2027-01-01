.. _reins_ui_thread:

The UI thread
#############

Everything that has to do with the display runs in a single thread, the :term:`UI thread`.
This page explains why, and what it means for your app.

One thread for everything
*************************

LVGL is not made for several threads: while one of them draws, no other one may change a widget.
Your app does not need a lock for this, which would be easy to forget.
There is a simple rule instead: only the UI thread uses LVGL.
If other code in your product cannot follow this rule, see :ref:`reins_lvgl_lock`.

It is the work queue of Zephyr's LVGL integration.
All of this runs there, one after the other:

* LVGL reads the touch panel, runs its timers and animations, and draws
* event callbacks of widgets, for example after a click
* the :term:`actions <action>` of all input devices
* ``open``, ``update``, ``action`` and ``close`` of all pages
* page changes and startup handlers
* ``init`` of all apps
* loading the :term:`settings <setting>` and the messages about a change of them

A :term:`transition` does not block this thread.
Reins starts it and returns, and LVGL draws one step after the other.
In between, ``update``, timers and your own work items run as usual.
At the end, a work item on this thread closes the old page.

So a page never has to protect its state, the :term:`app state` or its widgets.
Nothing else can happen until a callback returns.

Callbacks must not wait
***********************

The other side of this rule is that a callback stops the whole display.
If ``open`` waits for a sensor for half a second, the display does not react for half a second.

Therefore a callback only does what is quick: read a value, change a widget, ask for another page.
Leave everything that takes time to a service with a thread of its own.

From another thread
*******************

:c:func:`reins_open` and the other navigation functions can be called from any thread.
They store the request, and the UI thread does the rest.

Everything else has to go to the UI thread.
Submit a work item to the queue of LVGL:

.. code-block:: c

   #include <lvgl_zephyr.h>

   static void door_handler(struct k_work *work)
   {
           /* This runs on the UI thread. */
   }

   static K_WORK_DEFINE(door_work, door_handler);

   void door_opened(void)
   {
           k_work_submit_to_queue(lvgl_get_workqueue(), &door_work);
   }

.. important::

   The page can be closed by the time the work item runs.
   Do not keep pointers to widgets or to the page state outside the page.

.. _reins_lvgl_lock:

The lock of LVGL
================

Sometimes other code has to use LVGL on a thread of its own, for example a library that you cannot change.
Then it must hold the lock of LVGL:

.. code-block:: c

   lvgl_lock();
   /* Here this thread can use LVGL. */
   lvgl_unlock();

LVGL and Reins take the same lock for all their work on the UI thread: drawing, callbacks, page changes, actions and the status bar.
Callbacks of pages and widgets already run with the lock, so they do not have to take it.
Only a :term:`startup handler` runs without it.

The lock has a price, therefore the UI thread is still the better place:

* While another thread holds the lock, the display stops.
  Hold it only for a short time.
* The other thread does not know which page is open.
  A page change deletes the widgets of the old page.
* A thread that holds the lock must not wait for the UI thread, or for a thread that needs the lock.
  Otherwise all of them wait forever.
  For example, do not run a :ref:`shell command of Reins <reins_shell_commands>` and do not wait for the work queue of LVGL.
  :c:func:`reins_open` and the other navigation functions do not wait, so they are safe.

Showing new values on an open page
**********************************

If a :term:`service` publishes its values on a ``zbus`` channel, the page can :term:`watch` it, see :ref:`reins_data_updates`.
Reins then calls ``update`` of the page on the UI thread.

Without a channel, the page itself asks for the current value.
It creates a timer of LVGL in ``open``, which runs on the UI thread, too:

.. code-block:: c

   struct main_page {
           lv_obj_t *temperature;
           lv_timer_t *timer;
   };

   static void refresh(lv_timer_t *timer)
   {
           struct main_page *page = lv_timer_get_user_data(timer);

           lv_label_set_text_fmt(page->temperature, "%d °C", heater_temperature());
   }

   static int main_open(struct reins_page_context *ctx)
   {
           struct main_page *page = ctx->state;

           page->temperature = lv_label_create(reins_lvgl_container(ctx));
           if (page->temperature == NULL) {
                   return -ENOMEM;
           }

           page->timer = lv_timer_create(refresh, 200, page);

           return page->timer != NULL ? 0 : -ENOMEM;
   }

   static void main_close(struct reins_page_context *ctx)
   {
           struct main_page *page = ctx->state;

           lv_timer_delete(page->timer);
   }

``heater_temperature()`` belongs to the service and can be called from any thread.
Because ``close`` deletes the timer, it never uses a widget that does not exist any more.
Create the timer last: Reins does not call ``close`` if ``open`` returns an error.

The display comes last
**********************

The thread has a low priority, :kconfig:option:`CONFIG_LV_Z_LVGL_WORKQUEUE_PRIORITY`.
Drawing takes a lot of time on a small device, and the actual work of the device is more important.
With Reins, the default is 10 instead of 0.

The callbacks of your pages use the stack of this thread, and drawing needs a lot of it.
With Reins, the default of :kconfig:option:`CONFIG_LV_Z_LVGL_WORKQUEUE_STACK_SIZE` is 8192 instead of 4096 bytes.
The simulator does not find a stack that is too small, so measure it on a real device, for example with the :external+zephyr:ref:`thread_analyzer`.
