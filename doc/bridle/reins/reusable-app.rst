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

   An app with several pages has :ref:`more files <reins_app_structure>`.
   Then the pages also have to find the header of the app:

   .. code-block:: cmake

      if(CONFIG_BAKE)
        zephyr_library()
        zephyr_library_sources(
          bake_app.c
          pages/main.c
          pages/time.c
          )
        zephyr_library_include_directories(.)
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

If the products need different versions of a page, see :ref:`reins_page_versions`.
