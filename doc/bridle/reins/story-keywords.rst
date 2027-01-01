.. _reins_story_keywords:

Keywords for stories
####################

:ref:`Stories <reins_test_workflow>` consist of these keywords and of those that you define yourself.
Robot Framework ignores ``Given``, ``When``, ``Then``, ``And`` and ``But`` in front of a keyword.

An ``<element>`` is one of these:

* its id with ``id:`` in front, for example ``id:baking-time``, see :c:func:`reins_lvgl_set_id`
* its text, for example ``+5``

Texts must match exactly, including upper and lower case.
A keyword fails if it finds more than one element, because it is not clear which one is meant.

.. list-table:: Select something
   :header-rows: 1

   * - Keyword
     - Effect
   * - ``Choose    <element>``
     - moves the :term:`focus` to the element and selects it, for example a button
   * - ``Go Back To    <app>/<page>``
     - goes back, and checks that this leads to the page
   * - ``Open Page    <app>[/<page>]``
     - goes directly to a page, for the first step of a story

.. list-table:: Read something
   :header-rows: 1

   * - Keyword
     - Effect
   * - ``Page Should Be    <app>/<page>``
     - checks which page is visible
   * - ``Element Should Show    <element>    <text>``
     - checks the text of an element, or its value if it has no text;
       a list row shows two texts, its title and its value, and each of them is right;
       with ``within=20s`` as the last argument, this may take some time
   * - ``Element Should Keep Showing    <element>    <text>    for=3s``
     - checks that the text stays the same for this time
   * - ``Watch Screen Until Element Shows    <element>    <text>    within=40s``
     - returns all the different screens until then, each one like ``Get Screen``
   * - ``Screen Should Show    <text>``
     - checks that the text is somewhere on the display
   * - ``Screen Should Not Show    <text>``
     - checks that the text is not on the display
   * - ``Dialog Should Be Open    <kind>``
     - checks that a :term:`dialog` of the page is visible, of the kind ``message``, ``confirm``
       or ``choice``; with ``of=system``, a dialog of the system; with ``within=20s``, the dialog
       may need some time to open
   * - ``No Dialog Should Be Open``
     - checks that no dialog is visible
   * - ``Check That Texts Fit``
     - looks for texts that do not fit and returns the findings, see :ref:`reins_texts_that_fit`;
       the other keywords do this on their own when they see something new

While a dialog is visible, the keywords only see its elements.
``Choose`` with the text of an answer, such as ``Choose    Yes``, answers it.

These keywords only see the visible part of a page.
If a page is longer than the display, move the focus first.

.. list-table:: Input something
   :header-rows: 1

   * - Keyword
     - Effect
   * - ``Set Value    <element>    <number>``
     - changes the value of a slider step by step, like a user;
       fails if the element cannot have this value
   * - ``Change Language    <code>``
     - changes the language of the device, for example to ``de``;
       the app needs this language, see :ref:`reins_add_language`

.. list-table:: Control the device
   :header-rows: 1

   * - Keyword
     - Effect
   * - ``Start Device``
     - starts the app from the beginning, and waits until it is ready
   * - ``Stop Device``
     - stops the app, and fails if it has stopped by itself or logged an error that no step has accepted
   * - ``Error Should Be Logged    <text>``
     - checks that there is an error with this text in the log, and accepts it

.. list-table:: Build your own keywords
   :header-rows: 1

   * - Keyword
     - Effect
   * - ``Trigger Action    <name>``
     - triggers any :term:`action`, for example ``home``
   * - ``Get Screen``
     - returns the answer of ``reins screen``, see :ref:`reins_shell_commands`
   * - ``Send Command    <command>    <answer>``
     - sends any shell command, and returns the first line that matches the regular expression ``<answer>``;
       with ``timeout=5`` as the last argument, it waits for 5 seconds instead of 30

``Start Device``, ``Stop Device``, ``Error Should Be Logged`` and ``Send Command`` do not depend on Reins.
They are in a library of their own, :bridle_file:`scripts/robot/DeviceLibrary.py`, and the others in :bridle_file:`scripts/robot/ReinsLibrary.py`.
