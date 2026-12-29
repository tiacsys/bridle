.. _reins_reusable_app:

Use an app in several products
##############################

If several products use an app, each of them has to be able to switch it off.
Reins has a Kconfig template for that.

#. Include the template in the :file:`Kconfig` of the module that contains the app:

   .. code-block:: kconfig

      app := BAKE
      app-str := Bake
      source "$(ZEPHYR_BRIDLE_MODULE_DIR)/subsys/reins/Kconfig.template.app"

   It defines ``CONFIG_BAKE`` as the switch of the app, its position in the launcher, an option to hide it there, and its log level.
   The switch is on by default if Reins is enabled.

#. Compile the app only if it is enabled:

   .. code-block:: cmake

      if(CONFIG_BAKE)
        zephyr_library()
        zephyr_library_sources(bake.c)
      endif()

#. Use the options in the definition of the app:

   .. code-block:: c

      REINS_APP_DEFINE(bake, &bake_title, "main", struct bake,
                       .order = CONFIG_BAKE_ORDER,
                       .hidden = IS_ENABLED(CONFIG_BAKE_HIDDEN));

#. If the app needs more than Reins, put the template inside an ``if``.
   This app uses :ref:`layouts <reins_layouts>`, so it needs LVGL:

   .. code-block:: kconfig

      if REINS_BACKEND_LVGL

      config BAKE
              select REINS_LAYOUTS

      app := BAKE
      app-str := Bake
      source "$(ZEPHYR_BRIDLE_MODULE_DIR)/subsys/reins/Kconfig.template.app"

      endif # REINS_BACKEND_LVGL

   A ``depends on`` next to ``select`` would have no effect.

:ref:`reins_show_in_launcher` explains the position and the option to hide the app.
There is a complete example in :bridle_file:`tests/subsys/reins/external_app`.

.. _reins_page_versions:

Offer several versions of a page
********************************

Products can need different versions of the same page, for example with a slider or with buttons.
A second template lets the product select one of them, or bring a page of its own.

#. List the versions in a choice, and include the template after it.
   The names follow the scheme ``<APP>_PAGE_<PAGE>_<VERSION>``:

   .. literalinclude:: ../../../tests/subsys/reins/external_app/Kconfig
      :language: kconfig
      :start-at: app := GARAGE

   The template adds the version ``CUSTOM`` to the choice.
   The first version is the default.
   ``page-name`` is the name of the page in the code, with the name of the app.

#. Put each version into a file of its own, and compile only the selected one:

   .. literalinclude:: ../../../tests/subsys/reins/external_app/CMakeLists.txt
      :language: cmake
      :start-at: if(CONFIG_GARAGE)

   All versions define the same page with :c:macro:`REINS_PAGE_DEFINE`.

#. Put :c:macro:`REINS_APP_DECLARE` into a public header of the app.
   A page of the product needs it for the :ref:`app state <reins_app_state>`.

A product selects a version in its :file:`prj.conf`, for example with ``CONFIG_GARAGE_PAGE_LIGHT_DIMMER=y``.

To bring its own page, the product selects ``CUSTOM``:

.. code-block:: cfg

   CONFIG_GARAGE_PAGE_LIGHT_CUSTOM=y

It then defines the page in its own code, with the names of the app and the page:

.. literalinclude:: ../../../tests/subsys/reins/registry/src/main.c
   :language: c
   :start-at: static int light_open
   :end-at: REINS_PAGE_DEFINE(garage, light

If the page is missing, Reins reports its name when the device starts, see :ref:`reins_configuration_errors`.
