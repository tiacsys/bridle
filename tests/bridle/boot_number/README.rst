.. _tests-bridle-boot-number:

Boot Number Testing
###################

These tests read the number of the start with :c:func:`boot_number_get`. It must stay
the same as long as the device runs. On ``native_sim``, a script starts the firmware two
times, and the numbers must be different. With an entropy driver that always returns an
error, the log must have a warning.

.. code-block:: console

   $ west twister \
          --jobs 4 \
          --inline-logs \
          --testsuite-root bridle/tests/bridle/boot_number
