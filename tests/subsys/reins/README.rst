.. _tests-subsys-reins:

Reins Testing
#############

These test suites check :ref:`reins`:

* ``registry``: listing and finding apps and pages, including an app from a separate Zephyr module in the folder ``external_app``, and a page of this app that the image replaces.
* ``startup``: check of the configuration, startup handlers and start values of an app, with all possible errors in one image.
* ``navigation``: page changes in all variants, including transitions, pages that fail to open and requests from several threads, the state of an app, and the rules for dialogs.
* ``core_parts``: back stack and page pool on their own.
* ``home_fails``: what happens if not even the home page opens, for each choice in Kconfig.
* ``settings``: the language, how it is saved and loaded with a storage that counts and fails, and without a storage. Also texts with a number, the artificial language, and an image with one fixed language, without settings and without ``zbus``.
* ``dummy``: a small app, tested with the dummy backend in the same way as a product would do it.
* ``input``: from input events to actions, with buttons, knobs and an analog joystick, including a long press and an action of a separate Zephyr module.
* ``way_back``: whether a page needs a button that leads back, for a key, a knob, a joystick and the control in the status bar, and whether the build warns if there is no way home.
* ``status_bar``: the status bar, its items and the clock, without a display, on a small one with touch for each kind of control, and with a bar of the product.
* ``updates``: pages and status bar items that watch ``zbus`` channels, and a stress test with several senders, also with the address sanitizer.
* ``heater``: the heater of the :ref:`oven sample <reins-oven-sample>`, in an image without Reins.
* ``oven_logic``: the parts of the :ref:`oven sample <reins-oven-sample>` that do not draw: its app state and the presenters of its pages, in an image without LVGL, with a timer page that the test brings.
* ``shell``: the :ref:`shell commands <reins_shell_commands>`, without a display, on the simulated display, and while Reins is off.
* ``lvgl``: a small app on the simulated display, operated by touch, with and without a transition, its dialogs with and without effects, long texts that roll, bars that glide, and the check for widget memory that a page leaves behind.
* ``focus``: a small app operated by arrow keys and mouse wheel, with and without a touch panel.
* ``display_fails``: a display that is not ready at boot, or that does not switch on at the first try.
* ``theme``: a theme from a separate Zephyr module in the folder ``external_theme``, Chestnut with other fonts, a dialog of a theme, the contrast of the colors in both, and themes that are not complete.
* ``buckles``: the components of the library Buckles, including long texts and missing memory.
* ``layouts``: the layouts for pages, on a device with keys and on a small one with touch only.
* ``launcher``: the launcher with more apps than fit on the display, one of them from a separate Zephyr module.
* ``oven``: the :ref:`oven sample <reins-oven-sample>` on a small display, with its curve of the last minute, page changes while values arrive, and little widget memory, also with the address sanitizer.
* ``robot``: whether the keywords for :ref:`stories <reins_test_workflow>` notice mistakes, and whether the time stops between two commands if the image has this option.

The suites from ``lvgl`` on, and a part of ``shell``, need a display, which is simulated.
The others do not, because they use the :ref:`dummy backend <reins_test_without_display>`.
The folder ``test_backend`` wraps it for some of the suites, to record what Reins does, and to simulate errors and transitions.
The folder ``widget_memory`` helps others to use up the memory of LVGL.

A change does not need all of them, see :ref:`reins_run_tests`.
This command runs them all:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --verbose \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/subsys/reins

The suites with a display open a window.
Set ``SDL_VIDEODRIVER=dummy`` in the environment to run them without one, for example on a server.

API Reference
*************

   .. doxygengroup:: bridle_reins_registry_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_startup_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_navigation_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_core_parts_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_settings_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_dummy_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_home_fails_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_input_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_way_back_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_status_bar_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_updates_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_heater_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_oven_logic_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_shell_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_lvgl_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_focus_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_display_fails_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_theme_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_buckles_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_layouts_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_launcher_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_oven_tests
      :project: bridle
