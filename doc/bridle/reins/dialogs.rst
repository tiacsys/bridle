.. _reins_dialogs_reference:

Dialogs
#######

A :term:`dialog` is opened with :c:func:`reins_dialog_open` or :c:func:`reins_dialog_open_system`.
:ref:`reins_tell_or_ask` shows how to use them.

Options
*******

.. list-table::
   :header-rows: 1

   * - Option
     - Effect
   * - :kconfig:option:`CONFIG_REINS_DIALOG`
     - enables dialogs, an image without this option does not have their code
   * - :kconfig:option:`CONFIG_REINS_DIALOG_WAITING`
     - how many system dialogs can wait behind the visible one, 4 by default
   * - :kconfig:option:`CONFIG_REINS_DIALOG_DIM`
     - shows less of the page behind a dialog, on by default only in the simulator

The :term:`theme` can add effects, such as a shadow, see :ref:`reins_dialog_effects`.

Which dialog is visible
***********************

Only one dialog is visible at a time.

* A system dialog is more important than a dialog of a page.
* Among system dialogs, the higher priority wins.
  With the same priority, the one that was opened first wins.
* A covered dialog comes back with its focus when the more important one has closed.
* A page has at most one dialog.
* During a :term:`transition`, a new dialog waits until the new page is there.

While a dialog is visible, the page below goes on getting :term:`updates <update>`.
It does not get :term:`actions <action>` or touches.
A dialog of a page covers the page, but not the :ref:`status bar <reins_status_bar_reference>`.
A system dialog covers the whole display.
Code can still change the page below a system dialog.

When a dialog closes
********************

Reins calls ``answered`` exactly once for each dialog that it has accepted.
The answer is ``REINS_DIALOG_CANCELLED`` in these cases:

* The user goes back or home, only for a dialog of a page.
* The page closes, only for a dialog of a page.
  ``answered`` then runs before ``close``, so the :term:`page state` still exists.
* :c:func:`reins_dialog_close` was called.
* The time in ``timeout_ms`` has run out, it counts from the call that opens the dialog.
* Reins stops because not even the home page opens.

A dialog of a page does not close if the page change fails and the page stays.

In a choice dialog of a page on a device without a button for back, there is an additional answer that cancels.

If widget memory is short
*************************

:c:func:`reins_dialog_open` returns ``-ENOMEM``.
A system dialog waits, logs an error once, and Reins tries again every half second.
The page stays usable in this time.
