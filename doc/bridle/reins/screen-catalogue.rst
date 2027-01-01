.. _reins_screen_catalogue:

Show all screens to translators and designers
#############################################

Somebody who translates or designs an app wants to see its screens, but not build it.
The script :bridle_file:`scripts/reins/catalogue.py` makes web pages with all of them.
It runs the :ref:`stories <reins_test_workflow>` of the app, and takes a picture after each step, and when a dialog opens inside of a step.

The pages show:

* each story step by step, in each language
* each screen once, with all languages next to each other
* the names of the visible texts, to find them in the translation
* texts that are not translated, or that no story shows
* the texts that do not fit, see :ref:`reins_test_workflow`

Make the catalogue
******************

#. Install Robot Framework, see :ref:`reins_test_workflow`.

#. Run the script in the folder that contains ``bridle``:

   .. code-block:: console

      $ bridle/scripts/reins/catalogue.py

   It builds the samples launcher, oven and gallery.
   For a short first try, add ``--only launcher``.
   A developer can add ``--artificial`` for the artificial language, which shows each text longer.
   Translators do not need it.

#. Open :file:`catalogue/index.html` in a browser.

To pass the catalogue on, send the folder :file:`catalogue`.
It needs neither a server nor the internet.
The folder :file:`catalogue-build` contains the builds and the logs, and nobody else needs it.

Use your own app
****************

#. Build the app for the simulator, with all its languages and these options:

   .. code-block:: console

      $ west build -b native_sim/native/64 -S reins-sim -S reins-shell bake -- \
             -DCONFIG_REINS_SHELL_TIME=y -DCONFIG_NATIVE_SIM_SLOWDOWN_TO_REAL_TIME=n \
             -DCONFIG_REINS_TRANSITION_NONE=y -DCONFIG_SDL_DISPLAY_USE_HARDWARE_ACCELERATOR=n

#. Give the script the build folder and the stories:

   .. code-block:: console

      $ bridle/scripts/reins/catalogue.py --title Bake --build build \
             --stories bake/stories/*.robot

The stories stay as they are.
After each step, the script changes the language, takes the pictures, and changes it back.
So the stories only have to work in one language.
An app with one fixed language gets a catalogue with this language.

The pictures are the same in each run, because the time of the device stops between two commands, see :ref:`reins_shell_commands`.
If a picture differs from the last catalogue, the app has changed.

Compare dialogs with and without effects
****************************************

Make a second catalogue with the options for the effects, and add it to the first one:

.. code-block:: console

   $ bridle/scripts/reins/catalogue.py --only gallery -o with-effects \
          --extra-conf bridle/samples/reins/gallery/effects.conf
   $ bridle/scripts/reins/catalogue.py --only gallery --effects with-effects

Then each screen with a dialog also shows the pictures of the second catalogue.

With ``--extra-conf``, the script leaves out stories that only work without other options, such as the one that checks that all effects are off.
It prints their names, and the start page of this catalogue shows them.

Make it in CI
*************

The script needs neither a display nor a browser, so a CI job can run it with the same command.
Let the job keep the folder :file:`catalogue`, then everybody can download it.
Keep it also if the script fails: after a failed story, the pages are there and the start page names the story, but the exit code is 1.
