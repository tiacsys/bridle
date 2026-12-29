.. _reins_tell_or_ask:

Tell or ask the user something
##############################

A :term:`dialog` shows a short text on top of the page, and waits for an answer.
The code on this page is from the :ref:`oven sample <reins-oven-sample>`.

Dialogs are off by default, enable them with :kconfig:option:`CONFIG_REINS_DIALOG`.
There are three kinds:

.. list-table::
   :header-rows: 1

   * - Kind
     - The user answers with
   * - ``REINS_DIALOG_MESSAGE``
     - OK
   * - ``REINS_DIALOG_CONFIRM``
     - yes or no
   * - ``REINS_DIALOG_CHOICE``
     - one of a list of answers

Who opens the dialog
********************

Decide first whether the dialog belongs to a page.

.. list-table::
   :header-rows: 1

   * -
     - :term:`Dialog of a page <dialog>`
     - :term:`System dialog`
   * - Use it
     - for a question about what the user does on this page
     - for something that the user has to know on any page
   * - Function
     - :c:func:`reins_dialog_open`
     - :c:func:`reins_dialog_open_system`
   * - Called from
     - a callback of the page, on the :term:`UI thread`
     - any thread
   * - Back and home
     - cancel the dialog
     - do nothing
   * - Leave the page
     - cancels the dialog
     - does not change the dialog

Ask a question on a page
************************

#. Write the function for the answer, and open the dialog with the context of the page:

   .. literalinclude:: ../../../samples/reins/oven/src/pages/timer_presenter.c
      :language: c
      :start-after: /* [confirm] */
      :end-before: /* [confirm] */

This code is from a presenter, which keeps the context of its page in ``ctx``, see :ref:`reins_app_structure`.

Reins calls ``answered`` exactly once, on the UI thread.
The answer is ``REINS_DIALOG_YES``, ``REINS_DIALOG_NO``, or ``REINS_DIALOG_CANCELLED`` if the dialog closed without an answer.
So compare with the answer that you want, do not treat everything else as yes.

Tell the user about something in a service
******************************************

A :term:`service` does not know Reins, and no page exists all the time.
So write a small part of the product that listens to the service and opens the dialog:

.. literalinclude:: ../../../samples/reins/oven/src/alarm.c
   :language: c
   :start-after: /* [alarm] */
   :end-before: /* [alarm] */

The function returns the id of the dialog at once.
Pass it to :c:func:`reins_dialog_close` if the reason for the dialog is gone.

Keep the texts
**************

Reins copies the :c:struct:`reins_dialog`, but not the texts and not the list of answers.
Keep them unchanged until Reins has called ``answered``.
A string literal or a text from :c:macro:`REINS_TEXT_DEFINE` is always fine.
If you write a text into a buffer, do not change it while the dialog is open.

To let the texts follow the language, set ``title_id``, ``text_id``, ``yes_id``, ``no_id`` or ``answer_ids`` instead of the strings, see :ref:`reins_add_language`.

The answer that is focused first
********************************

A user can press a button just when a dialog appears.
So the :term:`focus` is first on the answer that changes nothing: ``no`` in a confirm dialog.
In a choice, it is the first answer of your list, so put a harmless one there.

Test it
*******

``reins screen`` tells which dialog is visible, and lists only its elements.
In a :ref:`story <reins_test_workflow>`, use ``Dialog Should Be Open``, then ``Choose`` the text of the answer, see :ref:`reins_story_keywords`.
A test without display uses the :ref:`dummy backend <reins_test_without_display>`, with ``reins_dummy_dialog()`` and ``reins_dummy_dialog_answer()``.
