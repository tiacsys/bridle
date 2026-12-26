.. _tests-subsys-reins:

Reins Testing
#############

These test suites check :ref:`reins`:

* ``registry``: listing and finding apps and pages, including an app from a separate Zephyr module in the folder ``external_app``.
* ``startup``: check of the configuration and startup handlers, with one image for each possible error.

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
