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

There is no launcher yet, so the position and the option to hide the app have no effect at the moment.

There is a complete example in :bridle_file:`tests/subsys/reins/external_app`.
