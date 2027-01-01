.. _reins_shell_commands:

Shell commands
##############

With these commands, a test program operates the GUI and finds out what is on the display.
The :ref:`keywords for stories <reins_story_keywords>` use them, see :ref:`reins_test_workflow`.
They work in the shell of Zephyr, see :external+zephyr:ref:`shell_api`.

.. warning::

   The commands can control the whole GUI.
   They are off by default, do not enable them in a product that you deliver.

.. list-table::
   :header-rows: 1

   * - Command
     - Effect
   * - ``reins screen``
     - tells what the user sees
   * - ``reins fit``
     - finds texts that the user cannot read completely
   * - ``reins open <app>[/<page>]``
     - opens a page, like :c:func:`reins_open` without arguments
   * - ``reins action <name>``
     - triggers an :term:`action`
   * - ``reins language [<code>]``
     - tells the current :ref:`language <reins_settings_reference>` and those of the image,
       with a code it selects one, only with :kconfig:option:`CONFIG_REINS_LANGUAGE_SWITCHABLE`
   * - ``reins preview [<code>]``
     - shows another language without choosing it, so it is not saved;
       without a code, it shows the chosen language again,
       only with :kconfig:option:`CONFIG_REINS_LANGUAGE_SWITCHABLE`
   * - ``reins texts``
     - lists the languages of the image, and all its texts in the current language
   * - ``reins wait <ms>``
     - waits, and tells the time since the start of the device, see `Stop the time`_
   * - ``reins capture <file>``
     - saves a screenshot on the PC, in the simple image format PPM
   * - ``reins capture <file> <count> <ms>``
     - saves ``<count>`` screenshots, one each ``<ms>`` milliseconds, as :file:`<file>-000.ppm`, :file:`<file>-001.ppm` and so on.
       The command answers after the first one, so the next commands are visible in the series.
       A series has 1 to 1000 files, one each 1 to 1000 ms, and ``<file>`` has at most 127 characters.

The names of the actions are ``previous``, ``next``, ``up``, ``down``, ``left``, ``right``, ``select``, ``back`` and ``home``, and those that the product defines with :c:macro:`REINS_ACTION_DEFINE`.
:ref:`reins_input_and_actions` explains what they do.
The commands do not need any input device, so they also work for a product that only has a touch panel.

``capture`` only works in the simulator, with a display in the color format RGB565.

Stop the time
*************

A temperature or a clock changes by itself, so two screenshots of the same page can be different.
With :kconfig:option:`CONFIG_REINS_SHELL_TIME`, the time of the simulator stops after each answer, and goes on with the next command.
Then the same commands always lead to the same screenshots.

``reins wait`` lets the time go on, and with it a series of screenshots.
After a command that is not from Reins, the time goes on until the next command of Reins has answered.
So do not use one in between if the screenshots have to be the same.

Try the commands
****************

This starts the app of the :ref:`tutorials <reins_tutorials>` with a shell in the terminal:

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -S reins-shell -t run bridle/samples/reins/tutorials/second_page

The snippet :ref:`snippet-reins-shell` enables the commands and connects the shell with the terminal.

To press a button, move the :term:`focus` to it and select it.
The first ``next`` only shows the focus, and the second one moves it to :guilabel:`Time`:

.. code-block:: none

   uart:~$ reins action next
   <inf> reins: Action next
   @reins {"ok":true,"page":"bake/main","settled":true}
   uart:~$ reins action next
   <inf> reins: Action next
   @reins {"ok":true,"page":"bake/main","settled":true}
   uart:~$ reins action select
   <inf> reins: Action select
   <inf> reins: Open: bake/time
   @reins {"ok":true,"page":"bake/time","settled":true}

Now ``reins screen`` tells what is on the new page.
The answer is one line, here it is shown on several:

.. code-block:: none

   uart:~$ reins screen
   @reins {"ok":true,"page":"bake/time","settled":true,"elements":[
      {"kind":"button","id":"status-home"},
      {"kind":"text","id":"status-title","text":"Time"},
      {"kind":"text","id":"status-clock","text":"--:--"},
      {"kind":"text","id":"baking-time","text":"30 min"},
      {"kind":"button","text":"-5","usable":true,"focused":true},
      {"kind":"button","text":"Back","usable":true},
      {"kind":"button","id":"longer","text":"+5","usable":true}]}

The first three belong to the :ref:`status bar <reins_status_bar_reference>`.

Answers
*******

Each command answers with one line.
It starts with ``@reins``, so that a program can tell it apart from log messages, and continues with JSON.
This is the answer if a command is not possible:

.. code-block:: none

   uart:~$ reins open bake/nix
   @reins {"ok":false,"error":"Page does not exist","name":"bake/nix"}

.. list-table::
   :header-rows: 1

   * - Key
     - Meaning
   * - ``ok``
     - ``false`` if the command was not possible
   * - ``error``, ``name``
     - only if ``ok`` is ``false``: the reason, and what it is about
   * - ``page``
     - the visible page after the command
   * - ``settled``
     - ``false`` if something was still moving when the command answered
   * - ``language``, ``languages``
     - only for ``reins language``, ``reins preview``, ``reins fit`` and ``reins texts``: the current code, and a list with the ``code`` and ``name`` of each language
   * - ``texts``
     - only for ``reins texts``: a list with the ``id`` and ``text`` of each text,
       and a text with a number has a list of its ``forms`` instead of ``text``.
       ``translated`` is ``false`` if the text has no translation into the current language, so it is in English.
   * - ``time``, ``stops``
     - only for ``reins wait``: the time in milliseconds, and whether it stops after an answer
   * - ``dialog``
     - only while a :term:`dialog` is visible: its ``kind`` (``message``, ``confirm`` or ``choice``),
       and ``system``, which is ``true`` for a :term:`system dialog`.
       The list ``elements`` then only contains the elements of the dialog.

A command answers when its effect is visible: the page has changed, the display is drawn, and nothing moves any more.
Colors do not fade while the commands are enabled, they change at once.
Commands also wait for the end of a :term:`transition`.
So a test program does not need any pauses.
Animations that never end do not count.
If it takes longer than :kconfig:option:`CONFIG_REINS_SHELL_TIMEOUT`, the command answers anyway, and ``settled`` is ``false``.

If a page exists but fails to open, ``ok`` is still ``true``.
Compare ``page`` with the one that you expect.

What the user sees
******************

The list ``elements`` in the answer of ``reins screen`` has one entry for each element, with these keys:

.. list-table::
   :header-rows: 1

   * - Key
     - Meaning
   * - ``kind``
     - ``text``, ``button``, ``value`` (such as a slider), ``switch``, ``choice`` or ``other``
   * - ``id``
     - the id from :c:func:`reins_lvgl_set_id`, if there is one
   * - ``text``
     - the text that belongs to the element, if there is one
   * - ``detail``
     - the second text of the element if there is one, for example the value of a list row
   * - ``value``
     - only for ``value`` and ``switch``, which is 0 or 1
   * - ``usable``
     - the user can operate it with keys, this is never the case in the status bar
   * - ``focused``
     - it has the :term:`focus`, and the user can see that
   * - ``editing``
     - the user is changing its value, so actions do not move the focus

The last three only appear if they are ``true``.
Elements that are hidden, or outside of the visible part of the page, are not in the list.
The :ref:`dummy backend <reins_test_without_display>` does not draw anything, so its list is always empty.

.. _reins_shell_fit:

Texts that do not fit
*********************

``reins fit`` looks at the visible page, the status bar and the dialog.
Its answer has an entry in the list ``findings`` for each text that the user cannot read completely:

.. code-block:: none

   uart:~$ reins fit
   @reins {"ok":true,"page":"shop/cart","settled":true,"language":"de",
      "languages":[{"code":"de","name":"Deutsch"},{"code":"en","name":"English"}],
      "width":240,"height":240,"findings":[
      {"problem":"shortened","text":"Einkaufsw...","id":"open-cart"}]}

If all texts fit, the list is empty.

.. list-table::
   :header-rows: 1

   * - ``problem``
     - Meaning
   * - ``cut``
     - the text is larger than its space, and the user cannot scroll to the rest
   * - ``shortened``
     - the text ends in dots, because there is not enough space
   * - ``covered``
     - something else lies over the text

The ``id`` is that of the text, or of the closest element around it that has one.
``width`` and ``height`` are the size of the display.

These are no findings:

* a hidden text, or one that the user can reach by scrolling up or down
* a text to the side, if its container only scrolls to the side or snaps from page to page
* a text that moves, so that the user sees all of it after some time
* a text that ends in dots now, but :ref:`rolls <reins_motion>` while its element has the focus
* the page below a dialog, because the dialog covers it on purpose

The command compares areas, not pixels.
So it can report a text that only touches a picture with a transparent edge.
A floating button over a list covers the text below it, although the user can scroll the list.
The command only knows labels, and not the texts that other widgets draw themselves, such as the list of a dropdown.

LVGL lets the user scroll most widgets in every direction, but nobody expects a list to move to the side.
So a text that is too wide for such a widget is ``cut``.

A backend that cannot check this answers with ``ok`` and ``supported``, which are both ``false``.
