.. _reins_write_theme:

Write a theme
#############

A product can bring its own :term:`theme`.
The theme is in a Zephyr module, so several products can use it.
The examples come from Meadow, a small but complete theme in :bridle_file:`tests/subsys/reins/external_theme`.

Add the theme to the build
**************************

#. Create a Zephyr module with the file :file:`zephyr/module.yml`:

   .. literalinclude:: ../../../tests/subsys/reins/external_theme/zephyr/module.yml
      :language: yaml
      :start-at: name:

#. Add the theme to the choice in the :file:`Kconfig` of the module.
   It selects the fonts and the parts of LVGL that it needs:

   .. literalinclude:: ../../../tests/subsys/reins/external_theme/Kconfig
      :language: kconfig
      :start-at: choice

#. Compile the theme only if it is selected:

   .. literalinclude:: ../../../tests/subsys/reins/external_theme/CMakeLists.txt
      :language: cmake
      :start-at: if(

#. If the manifest of the product does not contain the module, add its path to the :file:`CMakeLists.txt` of the product, before ``find_package()``:

   .. code-block:: cmake

      list(APPEND EXTRA_ZEPHYR_MODULES ${CMAKE_CURRENT_SOURCE_DIR}/../meadow)

#. Select the theme in the :file:`prj.conf` of the product:

   .. code-block:: cfg

      CONFIG_MEADOW_THEME=y

Set the roles
*************

#. Give each mandatory :term:`role` a color and a font.
   :ref:`reins_theme_roles` lists all roles.

   .. literalinclude:: ../../../tests/subsys/reins/external_theme/meadow.c
      :language: c
      :start-at: static const uint32_t colors
      :end-before: /* clang-format on

   .. literalinclude:: ../../../tests/subsys/reins/external_theme/meadow.c
      :language: c
      :start-at: static const lv_font_t
      :end-before: /* The other spaces

#. If you want other spaces than the default, set them.
   Each role that you leave out follows from another one:

   .. literalinclude:: ../../../tests/subsys/reins/external_theme/meadow.c
      :language: c
      :start-at: static const uint8_t spacing
      :end-before: static lv_style_t

#. Define :c:var:`reins_lvgl_theme`:

   .. literalinclude:: ../../../tests/subsys/reins/external_theme/meadow.c
      :language: c
      :start-at: const struct reins_lvgl_theme

If a mandatory role is missing, Reins stays off, and the log contains the role:

.. code-block:: none

   <err> reins_lvgl: The theme has no REINS_LVGL_COLOR_ERROR

Style the widgets
*****************

All functions are optional, see :c:struct:`reins_lvgl_theme`.

#. Prepare the styles in ``init``.
   To start from a theme of LVGL, make it the parent here.
   Chestnut does this, see :bridle_file:`subsys/reins/backends/lvgl/themes/chestnut.c`.

#. Add the styles to each new widget in ``apply``.

   .. literalinclude:: ../../../tests/subsys/reins/external_theme/meadow.c
      :language: c
      :start-at: static void meadow_apply
      :end-before: static void meadow_page

   Give each of these states its own style:

   .. list-table::
      :header-rows: 1

      * - State
        - Meaning
      * - ``LV_STATE_FOCUS_KEY``
        - The widget has the :term:`focus`, and the user works with keys.
      * - ``LV_STATE_EDITED``
        - The user changes the value of the widget with keys.
          The widget also has the focus.
      * - ``LV_STATE_PRESSED``
        - A finger or a mouse button is on the widget.
      * - ``LV_STATE_DISABLED``
        - The user cannot use the widget.

   Do not show a state only with another color, because some people do not see the difference.
   For example, a button in Chestnut that is disabled has only an outline.

#. Style the container of a page in ``page``, for example without a border.

#. If dialogs need another look than the plain one, change it in ``dialog``:

   .. literalinclude:: ../../../tests/subsys/reins/external_theme/meadow.c
      :language: c
      :start-at: static void meadow_dialog
      :end-before: #endif

   The function is only there with :kconfig:option:`CONFIG_REINS_LVGL_DIALOG_EFFECTS`.
   Select this option in the :file:`Kconfig` of the theme, so that other products do not pay for it:

   .. literalinclude:: ../../../tests/subsys/reins/external_theme/Kconfig
      :language: kconfig
      :start-at: config MEADOW_DIALOG_FRAME

   If you blur the page, the option must also depend on ``LV_Z_VDB_SIZE = 100``.
   For a shadow, use the styles ``shadow_...`` of LVGL and not ``drop_shadow_...``.
   Reins checks only for the first kind that there is enough memory.

#. If long texts or bars should move, select the options for it in the :file:`Kconfig` of the theme:

   .. code-block:: kconfig

      config MY_THEME_MOTION
              bool "Long texts and bars move"
              depends on MY_THEME && LV_USE_BAR
              select REINS_LVGL_TEXT_ROLL
              select REINS_LVGL_BAR_GLIDE

   The theme needs no code for this, see :ref:`reins_motion`.

Look at the theme
*****************

The gallery is an app that shows all roles, and the widgets in each state.

#. Enable the gallery in the :file:`prj.conf` of the product:

   .. code-block:: cfg

      CONFIG_REINS_APP_GALLERY=y

#. Open the gallery from the :term:`launcher`.
   If the product has no launcher, make the gallery the :term:`home page` for a while:

   .. code-block:: cfg

      CONFIG_REINS_HOME="gallery"

#. Compare the states on the pages ``gallery/widgets`` and ``gallery/buckles``.
   If two of them look the same, change a style.

#. Before you deliver the product, disable the gallery again.

If a page of the gallery does not open and the log contains ``Not enough widget memory``, increase :kconfig:option:`CONFIG_LV_Z_MEM_POOL_SIZE`.

You can also see the theme without the product, see :ref:`reins-gallery-sample`.

Check the contrast
******************

#. Check the colors in a test of the product:

   .. literalinclude:: ../../../tests/subsys/reins/theme/src/main.c
      :language: c
      :start-at: ZTEST(reins_theme, test_contrast)
      :end-at: }

   The log contains each pair of colors that is hard to read:

   .. code-block:: none

      <wrn> reins_lvgl: TEXT_MUTED on SURFACE has a contrast of 2.38, it needs 4.50

#. If a style mixes colors, for example for a pressed button, check the result with :c:func:`reins_lvgl_contrast`.

#. If the box of a dialog is translucent, open a dialog in the test and call :c:func:`reins_lvgl_check_dialog_contrast`.

The functions need :kconfig:option:`CONFIG_REINS_LVGL_CONTRAST`, which is enabled in each test with ztest.
They use the values of WCAG, and also check the colors that a display with RGB565 shows.
