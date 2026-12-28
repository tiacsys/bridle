.. _reins_test_without_display:

Test an app without a display
#############################

The dummy backend runs apps without a display.
Pages open and close, the back stack works, and actions reach the pages, but nothing is drawn.
So you can test how the pages of an app work together, on any board or simulator.

Use it for pages that do not draw anything themselves.
A page that calls a graphics library needs the backend for that library, also in a test.

#. Enable Reins in the :file:`prj.conf` of the test, and select the home page:

   .. code-block:: cfg

      CONFIG_ZTEST=y
      CONFIG_REINS=y
      CONFIG_REINS_HOME="lamp"

   The dummy is the default backend, :kconfig:option:`CONFIG_REINS_BACKEND_DUMMY`.

#. Send actions, and check which page is visible:

   .. code-block:: c

      #include <zephyr/ztest.h>

      #include <bridle/reins/backends/dummy.h>
      #include <bridle/reins/reins.h>

      ZTEST(lamp, test_colour_page)
      {
              reins_home();
              reins_dummy_sync();

              zassert_true(reins_dummy_action(REINS_ACTION_NEXT));
              zassert_equal_ptr(reins_dummy_visible(), reins_page_find("lamp/colour"));
      }

:c:func:`reins_dummy_action` waits until the page has changed.
After :c:func:`reins_open` and the other navigation functions, call :c:func:`reins_dummy_sync` before you check the result.
Do the same after you have published a value on a channel that the page watches.

The :term:`status bar` is off with this backend.
To test an item of your own, set ``CONFIG_REINS_STATUS_BAR_BRIDLE=y``.
Then :c:func:`reins_dummy_status_bar` returns everything that the bar shows in one line.

To simulate an error of the backend, define ``reins_backend`` in the test and forward the calls to ``reins_dummy_backend``.
The complete example is in :bridle_file:`tests/subsys/reins/dummy`, and the one with errors in :bridle_file:`tests/subsys/reins/test_backend`.
