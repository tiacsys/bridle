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

They do not need a display, because they use the :ref:`dummy backend <reins_test_without_display>`.
The folder ``test_backend`` wraps it for some of the suites, to record what Reins does and to simulate errors.

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --verbose \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/subsys/reins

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
