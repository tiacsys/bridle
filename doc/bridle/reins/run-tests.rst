.. _reins_run_tests:

Run the tests
#############

This guide is for changes to Reins itself.
To test an app of your own, see :ref:`reins_test_without_display` and :ref:`reins_test_workflow`.

To build an image takes much longer than to run it, and Reins gets more tests with each new part.
Therefore, the tests for a change and for a pull request have a fixed limit.
Only the full run becomes longer.

Select the tests
****************

.. list-table::
   :header-rows: 1
   :widths: 20 55 25

   * - When
     - Tests
     - Limit
   * - While you work
     - The test suite for your change
     - 1 minute
   * - Pull request
     - The test suites that you changed, and the basic set
     - 5 minutes, 20 images
   * - Last pull request of a stack, and each night
     - Everything on all platforms
     - None

The basic set has ten images that cover the main parts of Reins.
It finds most mistakes that reach other parts.
The full run finds the others.

Each test has at least one of these tags, and Twister selects tests by tag:

.. list-table::
   :header-rows: 1
   :widths: 30 70

   * - Tag
     - Tests
   * - ``basic``
     - The basic set
   * - ``reins_core``
     - Test suites of the core, they do not use LVGL
   * - ``reins_lvgl``
     - Test suites, samples and stories that use LVGL
   * - ``reins_story``
     - Stories
   * - ``reins_sample``
     - Samples with their stories, and test suites for the code of a sample

Run them
********

#. Install Robot Framework, see :ref:`reins_test_workflow`.
   Without it, Twister skips the stories and still succeeds.

#. If you do not want to see windows, or if there is no desktop, switch them off:

   .. code-block:: console

      $ export SDL_VIDEODRIVER=dummy

#. Run the command in the folder that contains ``bridle``.

   While you work, name the folder of the test suite:

   .. code-block:: console

      $ west twister -p native_sim/native/64 -T bridle/tests/subsys/reins/navigation

   For a pull request, also run the basic set:

   .. code-block:: console

      $ west twister -p native_sim/native/64 --tag basic \
             -T bridle/tests/subsys/reins -T bridle/samples/reins

   To look for a mistake in one part, select its tag, for example after a large change of the core:

   .. code-block:: console

      $ west twister -p qemu_cortex_m3 -T bridle/tests/subsys/reins --tag reins_core

   For the last pull request of a stack:

   .. code-block:: console

      $ west twister -p native_sim/native/64 -p qemu_cortex_m3 \
             -T bridle/tests/subsys/reins -T bridle/samples/reins
      $ west twister -p native_sim -T bridle/tests/subsys/reins

   The platform ``native_sim`` has 32 bit, as real devices do.
   It needs the 32-bit libraries of the PC, also those of SDL.

.. note::

   Always give Twister a folder with ``-T``.
   Without a folder, it builds all tests of Zephyr.
   To see the selection before you build, add ``--list-tests``.

What each test suite checks is in :ref:`tests-subsys-reins`.

Add a test
**********

Give a new test suite the tag ``reins_core`` or ``reins_lvgl``.
If only some of its images use LVGL, set the tags for each image, as in :bridle_file:`tests/subsys/reins/shell/tests.yaml`.

Put a new test into an image that exists.
Add an image only if the test needs another configuration, and give the reason in the commit message.

The basic set has a limit of ten images.
To add one, take another one out.
