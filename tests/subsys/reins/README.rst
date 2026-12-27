.. _tests-subsys-reins:

Reins Testing
#############

These test suites check :ref:`reins`:

* ``registry``: listing and finding apps and pages, including an app from a separate Zephyr module in the folder ``external_app``.
* ``startup``: check of the configuration and startup handlers, with one image for each possible error.
* ``navigation``: page changes in all variants, including pages that fail to open and requests from several threads.
* ``core_parts``: back stack and page pool on their own.
* ``home_fails``: what happens if not even the home page opens, for each choice in Kconfig.
* ``dummy``: a small app, tested with the dummy backend in the same way as a product would do it.
* ``input``: from input events to actions, with buttons, knobs and an analog joystick, including a long press and an action of a separate Zephyr module.
* ``shell``: the :ref:`shell commands <reins_shell_commands>`, without a display, on the simulated display, and while Reins is off.
* ``lvgl``: a small app on the simulated display, operated by touch, and the check for widget memory that a page leaves behind.
* ``focus``: a small app operated by arrow keys and mouse wheel, with and without a touch panel.
* ``display_fails``: a display that is not ready at boot, or that does not switch on at the first try.
* ``theme``: a theme of the product, Chestnut with other fonts, and a theme that is not complete.

Apart from the last four and a part of ``shell``, they do not need a display, because they use the :ref:`dummy backend <reins_test_without_display>`.
The folder ``test_backend`` wraps it for some of the suites, to record what Reins does and to simulate errors.

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --verbose \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/subsys/reins

The suites ``shell``, ``lvgl``, ``focus`` and ``theme`` open a window.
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

   .. doxygengroup:: bridle_reins_dummy_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_home_fails_tests
      :project: bridle

   .. doxygengroup:: bridle_reins_input_tests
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
