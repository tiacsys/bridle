.. _reins_add_language:

Add a language
##############

This guide shows how to add the translations of a language to an image.
|BRIDLE| has German.
English is always there, it is the text in :c:macro:`REINS_TEXT_DEFINE`.
A language and its translations are constant data, they need no RAM.
On a Raspberry Pi Pico, German adds about 4.4 KB of flash to the oven sample with settings, mostly for the larger fonts.

Use German
**********

#. Enable German and the settings in :file:`prj.conf`, or in a file of its own:

   .. literalinclude:: ../../../samples/reins/oven/german.conf
      :language: cfg
      :start-at: CONFIG_ZBUS

   :kconfig:option:`CONFIG_REINS_LANGUAGE_DE` adds German texts for Reins, its apps and the gallery, and fonts with German letters.

#. Add the German texts of your product, see below.

#. Select German with :c:func:`reins_language_set`, see :ref:`reins_change_language`.
   To start in German, set :kconfig:option:`CONFIG_REINS_LANGUAGE_DEFAULT` to ``de``.

Translate your texts
********************

#. Write one :c:macro:`REINS_TRANSLATION_DEFINE` for each text and language.
   The first parameter is the code of the language, the second one is the name of the text:

   .. literalinclude:: ../../../samples/reins/oven/src/oven_de.c
      :language: c
      :start-at: REINS_TRANSLATION_DEFINE(de, oven_title
      :end-at: REINS_TRANSLATION_DEFINE(de, oven_left

   The link fails if there is no language or no text of this name, or if a text has two translations.
   A text without a translation appears in English.

#. Add the file to the image only with the language, in :file:`CMakeLists.txt`:

   .. code-block:: cmake

      target_sources_ifdef(CONFIG_REINS_LANGUAGE_DE app PRIVATE src/oven_de.c)

A translation of a format string takes the same arguments in the same order, such as ``%d``.
Reins checks this at the start, see :ref:`reins_configuration_errors`.
So it also rejects a plain text with a ``%`` that looks like a conversion in only one language.

Show texts that follow the language
***********************************

The title of a page, the status bar, the rows and buttons of the Buckles and the dialogs follow the language by themselves.
Pass the text, not the string:

* For a label, call :c:func:`reins_lvgl_set_text` instead of ``lv_label_set_text()``.
* For a row or a button of the Buckles, set ``title_id``.
* For a dialog, set ``title_id``, ``text_id``, ``yes_id``, ``no_id`` or ``answer_ids``.

A string from :c:func:`reins_text` stays in the language of that moment.

A page that formats a text itself formats it again after a change.
Let it :term:`watch` the channel :c:var:`reins_language_chan`, and update the texts in its ``update`` callback:

.. literalinclude:: ../../../samples/reins/oven/src/oven_app.c
   :language: c
   :start-at: #ifdef CONFIG_REINS_SETTINGS
   :end-at: #endif

The page, its widgets and the focus stay as they are.
Reins changes the texts after a :term:`transition` has ended.

A :term:`system dialog` with a formatted text must not change the string while it is open.
Close the dialog and open it again, as the :ref:`oven sample <reins-oven-sample>` does in :bridle_file:`samples/reins/oven/src/alarm.c`.

Add another language
********************

#. Define the language once, with its code and its own name:

   .. literalinclude:: ../../../subsys/reins/languages/de.c
      :language: c
      :start-at: REINS_LANGUAGE_DEFINE
      :end-at: REINS_LANGUAGE_DEFINE

#. Translate your texts, and the texts of Reins that the product uses.
   The buttons of the dialogs are ``reins_dialog_ok``, ``reins_dialog_yes``, ``reins_dialog_no`` and ``reins_dialog_cancel``.
   The names of all texts are the first parameter of :c:macro:`REINS_TEXT_DEFINE`.

#. If the language needs characters that the fonts do not have, make fonts with them.
   The script :bridle_file:`scripts/fonts/reins_fonts.py` makes Montserrat with the symbols of LVGL.
   It needs ``lv_font_conv`` 1.5.2, which needs Node.js:

   .. code-block:: console

      $ python3 bridle/scripts/fonts/reins_fonts.py --output=src/fonts \
            --name=my_font --characters='éèàçÉ'

   Use the fonts as :ref:`reins_change_the_look` shows.

Check the translations
**********************

Two tests of |BRIDLE| are a model for a product:

* all texts of the image have a translation into each language,
* the fonts of the :term:`theme` have all characters of all texts.

Both are in :bridle_file:`tests/subsys/reins/oven/src/main.c`.
Also look at each page on the smallest display, because a long text does not fit everywhere.
