.. _reins_show_in_launcher:

Show your app in the launcher
#############################

The :term:`launcher` is an app that lists all other apps.
It finds them by itself, so you do not have to add your app to a list.
What it shows is the title of the app, the second parameter of :c:macro:`REINS_APP_DEFINE`.

The launcher is enabled by default if the product uses LVGL, see :kconfig:option:`CONFIG_REINS_APP_LAUNCHER`.
There is a complete example in :ref:`reins-launcher-sample`.

Select the home page
********************

If the launcher is enabled and the product does not set :kconfig:option:`CONFIG_REINS_HOME`, the launcher is the :term:`home page`.
If your :file:`prj.conf` contains this option, remove it.

To start with another page, set the option, and open the launcher from there:

.. code-block:: c

   reins_open("launcher", NULL, 0);

Change the position
*******************

Apps with a lower number come first, and apps with the same number are sorted by their name, not by their title.
The number is 0 if the app does not set it.

* If the app uses the :ref:`Kconfig template <reins_reusable_app>`, the product sets the position in its :file:`prj.conf`.
  The default is 100:

  .. code-block:: cfg

     CONFIG_BAKE_ORDER=10

* If not, the app sets it itself:

  .. code-block:: c

     REINS_APP_DEFINE(bake, &bake_title, "main", struct bake, .order = 10);

Hide an app
***********

A hidden app is not in the launcher, but other apps can still open its pages.
Set ``CONFIG_BAKE_HIDDEN=y`` in the :file:`prj.conf`, or ``.hidden = true`` in :c:macro:`REINS_APP_DEFINE`.

Leave the launcher out
**********************

A product with only one app does not need a launcher:

.. code-block:: cfg

   CONFIG_REINS_APP_LAUNCHER=n
   CONFIG_REINS_HOME="bake"

This is also how a product brings a launcher of its own.
Like the one of Reins, it can go through all apps with :c:func:`reins_app_next`:

.. literalinclude:: ../../../subsys/reins/apps/launcher/launcher.c
   :language: c
   :start-at: static int launcher_open
   :end-before: REINS_APP_DEFINE
