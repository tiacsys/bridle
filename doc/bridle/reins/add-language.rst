.. _reins_add_language:

Add a language
##############

This guide shows how to add the translations of a language to an image.
|BRIDLE| has German.
English is always there, it is the text in :c:macro:`REINS_TEXT_DEFINE` and :c:macro:`REINS_TEXT_PLURAL_DEFINE`.
A language and its translations are constant data, they need no RAM.

.. _reins_fixed_language:

One fixed language, or languages that change
********************************************

An image has one of these two:

:kconfig:option:`CONFIG_REINS_LANGUAGE_FIXED`
   The image shows one language, and nobody can change it.
   It has only the translations into this language, and all English texts.
   It needs no settings and no ``zbus``.
   This is the default without :kconfig:option:`CONFIG_REINS_SETTINGS`.

:kconfig:option:`CONFIG_REINS_LANGUAGE_SWITCHABLE`
   The image has English and all languages that you add, and the user can change the language.
   This is the default with :kconfig:option:`CONFIG_REINS_SETTINGS`.

The code of the apps is the same for both, so you can change this choice later.

.. list-table:: The oven sample on a Raspberry Pi Pico, in bytes
   :header-rows: 1

   * - Languages
     - RAM
     - Flash
   * - only English
     - 78800
     - 401600
   * - only German
     - 78800
     - 406796
   * - English and German, the user can change it
     - 78912
     - 407688

These are builds for ``rpi_pico/rp2040/bbe`` with the shield ``waveshare_pico_lcd_1_3``.
The fonts with German letters need 3922 bytes more than those of LVGL.
The last line has no storage for the settings, a storage needs more.

Use German
**********

#. If the product only shows German, make it the language of the image in :file:`prj.conf`, or in a file of its own:

   .. literalinclude:: ../../../samples/reins/oven/german_only.conf
      :language: cfg
      :start-at: CONFIG_REINS_LANGUAGE_DEFAULT

#. If the user can change the language, enable German and the settings instead:

   .. literalinclude:: ../../../samples/reins/oven/german.conf
      :language: cfg
      :start-at: CONFIG_ZBUS

   Then select German with :c:func:`reins_language_set`, see :ref:`reins_change_language`.
   To start in German, set :kconfig:option:`CONFIG_REINS_LANGUAGE_DEFAULT` to ``de`` as well.

#. Add the German texts of your product, see below.

In both cases, :kconfig:option:`CONFIG_REINS_LANGUAGE_DE` adds German texts for Reins, its apps and the gallery, and fonts with German letters.
If German is the fixed language, this option is on by default.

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

.. _reins_text_with_number:

Write texts with a number
*************************

"1 minute" and "2 minutes" are two forms of one text.
Define such a text with :c:macro:`REINS_TEXT_PLURAL_DEFINE`, so that Reins selects the form.

#. Define the English text for 1, and the text for all other numbers:

   .. literalinclude:: ../../../samples/reins/oven/src/alarm.c
      :language: c
      :start-at: REINS_TEXT_PLURAL_DEFINE(alarm_over
      :end-at: minutes is over

#. Translate it with :c:macro:`REINS_TRANSLATION_PLURAL_DEFINE`, and give each form its name.
   German has the same two forms as English:

   .. literalinclude:: ../../../samples/reins/oven/src/oven_de.c
      :language: c
      :start-at: REINS_TRANSLATION_PLURAL_DEFINE(de, alarm_over
      :end-at: Minuten ist um

#. Get the form with :c:func:`reins_text_plural`, and format it with the number:

   .. literalinclude:: ../../../samples/reins/oven/src/alarm.c
      :language: c
      :dedent:
      :start-at: snprintk(text
      :end-at: snprintk(text

#. Format the text again after a change of the language, see below.

A form can leave out the last arguments, such as the number in "one minute".
It cannot leave out an argument that has another one after it.
For example, each form of ``%d minutes of %s`` needs the ``%d``.
The form ``other`` has all arguments of the English text.
Reins checks each form at the start.

If a translation does not have a form, Reins uses its form ``other``.
A text without a translation appears in English, with the English form for the number.

Show texts that follow the language
***********************************

The title of a page, the status bar, the rows and buttons of the Buckles and the dialogs follow the language by themselves.
Pass the text, not the string:

* For a label, call :c:func:`reins_lvgl_set_text` instead of ``lv_label_set_text()``.
* For a row or a button of the Buckles, set ``title_id``.
* For a dialog, set ``title_id``, ``text_id``, ``yes_id``, ``no_id`` or ``answer_ids``.

A string from :c:func:`reins_text` stays in the language of that moment.

A page that formats a text itself formats it again after a change.
Let it :term:`watch` the language with :c:macro:`REINS_PAGE_WATCH_LANGUAGE`:

.. literalinclude:: ../../../samples/reins/oven/src/pages/main.c
   :language: c
   :start-at: REINS_PAGE_WATCH_LANGUAGE(oven, main)
   :end-at: REINS_PAGE_WATCH_LANGUAGE(oven, main)

In the ``update`` callback, :c:func:`reins_is_language_chan` tells that this call is about the language:

.. literalinclude:: ../../../samples/reins/oven/src/pages/main.c
   :language: c
   :dedent:
   :start-at: if (reins_is_language_chan(channel))
   :end-before: if (channel == &baking_channel)

With a fixed language, this call never comes, also not after ``open``.
So format the text in ``open``, too.

The page, its widgets and the focus stay as they are.
Reins changes the texts after a :term:`transition` has ended.

A :term:`system dialog` with a formatted text must not change the string while it is open.
Close the dialog and open it again, as the :ref:`oven sample <reins-oven-sample>` does in :bridle_file:`samples/reins/oven/src/alarm.c`.
Code that is not a page uses :c:macro:`REINS_LANGUAGE_LISTENER_DEFINE` for that.

With a fixed language, these macros and the code for them add nothing to the image, and you need no ``#ifdef``.

Add another language
********************

#. Define the language once, with its code and its own name:

   .. literalinclude:: ../../../subsys/reins/languages/de.c
      :language: c
      :start-at: REINS_LANGUAGE_DEFINE
      :end-at: REINS_LANGUAGE_DEFINE

#. If the language does not use its forms as English does, give it a rule.
   English has the form ``one`` for 1, and the form ``other`` for all other numbers.
   The rule is a function that gets the number without its sign, and returns one of :c:enum:`reins_plural_form`:

   .. literalinclude:: ../../../tests/subsys/reins/settings/src/main.c
      :language: c
      :start-at: static enum reins_plural_form portuguese
      :end-at: REINS_LANGUAGE_DEFINE(pt_BR

   The six forms are the plural categories of the `Unicode CLDR`_, which also has the rules of most languages.
   If the form ``one`` is also for numbers such as 21, its text needs the number.

#. Translate your texts, and the texts of Reins that the product uses.
   The buttons of the dialogs are ``reins_dialog_ok``, ``reins_dialog_yes``, ``reins_dialog_no`` and ``reins_dialog_cancel``.
   The names of all texts are the first parameter of :c:macro:`REINS_TEXT_DEFINE` or :c:macro:`REINS_TEXT_PLURAL_DEFINE`.

#. If this is the fixed language, set :kconfig:option:`CONFIG_REINS_LANGUAGE_DEFAULT` to its code.
   Your files can have more languages, the image does not get them.

#. If the language needs characters that the fonts do not have, make fonts with them.
   The script :bridle_file:`scripts/fonts/reins_fonts.py` makes Montserrat with the symbols of LVGL.
   It needs ``lv_font_conv`` 1.5.2, which needs Node.js:

   .. code-block:: console

      $ python3 bridle/scripts/fonts/reins_fonts.py --output=src/fonts \
            --name=my_font --characters='éèàçÉ'

   Use the fonts as :ref:`reins_change_the_look` shows.

Check the translations
**********************

These tests of |BRIDLE| are a model for a product:

* all texts of the image have a translation into each language,
* each translation of a text with a number has all forms that its language uses,
* the fonts of the :term:`theme` have all characters of all texts.

They are in :bridle_file:`tests/subsys/reins/oven/src/main.c`.
Also look at each page on the smallest display, because a long text does not fit everywhere.
Before you have a translation, :ref:`an artificial language <reins_find_tight_places>` shows such places.

.. _Unicode CLDR: https://www.unicode.org/cldr/charts/latest/supplemental/language_plural_rules.html
