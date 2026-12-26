.. _tests-shields-grove-btn-legacy-dts-bindings:

Grove Button Shields DTS Binding (deprecated)
#############################################

This integration test verifies the DTS binding of the :ref:`grove_button_shield_legacy`
against all possible :external+zephyr:term:`boards <board>`
and shields that are supported by :external+zephyr:ref:`Zephyr <boards>`
and :ref:`Bridle <boards>`.

It does not run in the CI of Bridle, because the shield tests would take much longer
(about 640% more time for about 550 more tests).

Depending on the number of compatible boards, this test suite will take several
hours to complete (:bbl:`≈18.50h` for :ibl:`≈195 test scenarios` on
:ibl:`≈1500 platforms`) – :brd:`MAY FAIL – NOT EVALUATED`:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --verbose \
             --inline-logs \
             --quarantine-list bridle/tests/quarantine.yaml \
             --testsuite-root bridle/tests/shields/grove_btn_legacy/dts_bindings

With the option :code:`--cmake-only` the time for testing can be reduced
significantly, but then the runtime filter will not act as expected and
the filtering rules become ineffective – :brd:`MAY FAIL – NOT EVALUATED`:

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --verbose \
             --cmake-only \
             --inline-logs \
             --quarantine-list bridle/tests/quarantine.yaml \
             --testsuite-root bridle/tests/shields/grove_btn_legacy/dts_bindings

Even more time can be saved with the option :code:`--integration` by limiting
the test runs to the boards currently supported by this shield and that will
be used for maintenance (checks only :bbl:`≈2.60%` of all platforms in about
:bbl:`≈2.30h`):

   .. code-block:: console

      $ west twister \
             --jobs 4 \
             --verbose \
             --cmake-only \
             --inline-logs \
             --integration \
             --quarantine-list bridle/tests/quarantine.yaml \
             --testsuite-root bridle/tests/shields/grove_btn_legacy/dts_bindings
