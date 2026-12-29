.. _reins_test_workflow:

Test a workflow
###############

A story tests what a user wants to do with your app, from the first page to the result.
It runs the app in the simulator, operates it like a user, and checks what is on the display.
Stories are written for `Robot Framework`_, and Twister runs them like any other test.

This guide tests the app of the tutorial :ref:`reins_second_page`.
Its user changes the baking time, goes back to the main page, and expects that the time is still there afterwards.

.. _Robot Framework: https://robotframework.org

Write a story
*************

#. Install Robot Framework in the Python environment in which you use ``west``:

   .. code-block:: console

      $ pip install --requirement bridle/zephyr/requirements-reins.txt

#. Give an id to each element that the story needs:

   .. code-block:: c

      reins_lvgl_set_id(page->minutes, "baking-time");
      reins_lvgl_set_id(more, "longer");

   The id says what the element is for, so the story does not depend on its text or its look.
   In a product, the ids are not in the image, see :kconfig:option:`CONFIG_REINS_ELEMENT_IDS`.

#. Create the file :file:`stories/baking_time.robot` in the folder of your app:

   .. literalinclude:: ../../../samples/reins/tutorials/second_page/stories/baking_time.robot
      :language: robotframework
      :start-at: *** Settings ***

   The section ``Test Cases`` contains the story, in the words of the user.
   The section ``Keywords`` says what each step does, and only there you see ids and names of pages.

   The build creates :file:`reins.resource`, it contains the path of the simulator and the keywords.
   ``Start Device`` starts the app from the beginning for each story, so no story depends on another one.

#. Add the stories to the :file:`tests.yaml` of your app:

   .. literalinclude:: ../../../samples/reins/tutorials/second_page/tests.yaml
      :language: yaml
      :start-at: bridle.sample.reins.tutorial.second_page.stories:
      :dedent: 2

#. Run them:

   .. code-block:: console

      $ west twister -p native_sim/native/64 -T bridle/samples/reins/tutorials/second_page

.. note::

   If Twister does not find Robot Framework, it skips the stories and still succeeds.
   Check in CI that the command ``robot`` exists.

Find out why a story fails
**************************

A failed check tells what the user sees instead:

.. code-block:: none

   "id:baking-time" does not show "35 min". Page bake/time shows: text "30 min" [baking-time],
   button "-5" (focused), button "Back", button "+5" [longer]

Twister counts all stories in a file as one test.
The report :file:`log.html` in the build folder of the test has each story with its steps, the screens and the log of the device.

A story also fails if the device logs an error.
If the error is part of the story, accept it with ``Error Should Be Logged``.

To run a single story again without a new build, and to watch it in a window, start Robot Framework yourself.
Replace ``wayland`` with ``x11`` if your desktop uses that:

.. code-block:: console

   $ west build -b native_sim/native/64 -S reins-sim -S reins-shell bridle/samples/reins/tutorials/second_page
   $ SDL_VIDEODRIVER=wayland robot --variable BUILD_DIR:$PWD/build --outputdir build --test "*Survives*" \
        bridle/samples/reins/tutorials/second_page/stories

With sysbuild, ``BUILD_DIR`` is the folder of the app inside of the build folder.

Write stories that last
***********************

Start with what a user does with every device: select something, read something, input something.
Then follow these rules:

* Each step names its place and its thing.
  "The cook goes back to the main page" is clear, "goes back" is not.
* Say what the user wants, not how the display looks.
  "Sets the baking time to 45 min" is still right when the slider becomes a wheel.
* A time only belongs in a story if the user cares about it.
  How long the test waits belongs in the step, with a comment why this is long enough.
* Check the result that matters.
  An oven also passes 100 °C on its way to 180 °C.
  So the story checks that it *holds* 100 °C.
* Stories use :term:`actions <action>`, so they are the same for every product with this app.
  Test somewhere else whether a button is connected to the right pin.

The stories of the :ref:`oven sample <reins-oven-sample>` show all of this:

.. literalinclude:: ../../../samples/reins/oven/stories/baking.robot
   :language: robotframework
   :start-at: *** Test Cases ***
   :end-before: *** Keywords ***

Values that change by themselves
********************************

Every keyword returns when its effect is visible, so you do not need pauses.
The temperature of an oven is different, because it changes without the user.
Tell the check how long it may take, or how long the value has to stay:

.. literalinclude:: ../../../samples/reins/oven/stories/baking.robot
   :language: robotframework
   :start-at: The oven heats up to
   :end-before: The baking time on the

All keywords are in :ref:`reins_story_keywords`.
