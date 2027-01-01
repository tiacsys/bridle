.. _reins_run_at_startup:

Run code before the home page opens
###################################

A product can define a :term:`startup handler`, for example to open an assistant when the device is used for the first time:

.. code-block:: c

   #include <bridle/reins/reins.h>

   static int first_use(void)
   {
           return is_configured() ? 0 : reins_open("setup/language", NULL, 0);
   }

   REINS_STARTUP_DEFINE(first_use, first_use);

``is_configured()`` is a function of your product.

* The handler runs once on the :term:`UI thread`, when the check of the configuration has found no errors.
  So it must not wait for anything, see :ref:`reins_ui_thread`.
* Reins does not hold the :ref:`lock of LVGL <reins_lvgl_lock>` meanwhile.
  If the handler uses LVGL, it has to take the lock itself.
* If it calls :c:func:`reins_open`, that page opens on top of the :term:`home page`.
* The apps have not set their :ref:`start values <reins_app_init>` yet.
  So do not change the state of an app in a handler.
* If it returns an error, Reins writes it to the log and continues.
* If there are several handlers, their order is not defined.
