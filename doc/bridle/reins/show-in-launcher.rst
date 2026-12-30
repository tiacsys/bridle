.. _reins_show_in_launcher:

Show your app in the launcher
#############################

The :term:`launcher` is an app that lists all other apps.
It finds them by itself, so you do not have to add your app to a list.
It shows the title of the app, which is the second parameter of :c:macro:`REINS_APP_DEFINE`, and its icon.

The launcher is enabled by default if the product uses LVGL, see :kconfig:option:`CONFIG_REINS_APP_LAUNCHER`.
There is a complete example in :ref:`reins-launcher-sample`.

Select the home page
********************

If the launcher is enabled and the product does not set :kconfig:option:`CONFIG_REINS_HOME`, the launcher is the :term:`home page`.
If your :file:`prj.conf` contains this option, remove it.

To start with another page, set the option, and open the launcher from there:

.. code-block:: c

   reins_open("launcher", NULL, 0);

Give the app an icon
********************

#. Name the icon in the :file:`CMakeLists.txt` of the app, see :ref:`reins_add_icon`:

   .. code-block:: cmake

      reins_icons(COLOR food LAUNCHER)

   With ``LAUNCHER``, the icon has the size that the launcher of this image shows.
   Without the launcher, the icon needs no flash.

#. Set the icon of the app:

   .. literalinclude:: ../../../samples/reins/oven/src/oven_app.c
      :language: c
      :start-at: REINS_APP_DEFINE

If only some apps have an icon, the launcher shows the same one for all others.
If no app has an icon, the list only has titles.

Choose a list or a grid
***********************

The page of the launcher has two :ref:`versions <reins_page_versions>`:

.. list-table::
   :header-rows: 1
   :widths: 50 50

   * - Option
     - Page
   * - :kconfig:option:`CONFIG_REINS_APP_LAUNCHER_PAGE_MAIN_LIST` (default)
     - One row for each app, with a small icon.
       There is space for long titles.
   * - :kconfig:option:`CONFIG_REINS_APP_LAUNCHER_PAGE_MAIN_GRID`
     - Tiles with a large icon and the title below it.
       Two tiles are next to each other with 240 pixels, and three with 320 pixels.
       Each icon needs about 7 KB of flash instead of 2 KB.

With :kconfig:option:`CONFIG_REINS_APP_LAUNCHER_PAGE_MAIN_CUSTOM`, the product defines the page ``launcher/main`` itself.
The icons of the apps then have the small size.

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
   :start-at: const struct reins_app *launcher_next
