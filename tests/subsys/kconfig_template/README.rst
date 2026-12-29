.. _tests-subsys-kconfig-template:

Kconfig Template Testing
########################

This test suite creates four small subsystems with the
:ref:`Kconfig templates for subsystems <app_build_system_subsys_templates>`
and checks the resulting options: one without a thread, one with a thread, one
with its own defaults, and one that stays disabled.

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --verbose \
             --inline-logs \
             --integration \
             --testsuite-root bridle/tests/subsys/kconfig_template

API Reference
*************

   .. doxygengroup:: bridle_kconfig_template_tests
      :project: bridle
