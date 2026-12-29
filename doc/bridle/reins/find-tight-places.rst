.. _reins_find_tight_places:

Find places that are too small for a translation
################################################

Many languages need more space than English.
Reins has an artificial language that shows each English text longer and in brackets, such as ``[Timer~~~~]``.
With this language, you see such places before a real translation exists.

The code of the language is ``qps_ploc``.
Its texts are at least 40 percent longer than the English texts, and short texts grow more.
Only texts with more than about 200 characters grow by less.
It has all texts of :c:macro:`REINS_TEXT_DEFINE` and :c:macro:`REINS_TEXT_PLURAL_DEFINE`, also those of your product.
You write no translations for it.

#. Build your product for the simulator, with the artificial language as the :ref:`fixed language <reins_fixed_language>`:

   .. code-block:: console

      $ west build -b native_sim/native/64 -S reins-sim -S reins-shell -t run \
            bridle/samples/reins/oven -- '-DCONFIG_REINS_LANGUAGE_DEFAULT="qps_ploc"'

   If the user can change the language, enable :kconfig:option:`CONFIG_REINS_LANGUAGE_PSEUDO` instead.
   Then select the language with :c:func:`reins_language_set`, or in the shell with ``reins language qps_ploc``.

#. Open each page and each dialog, on the smallest display of the product.
   If you have stories, they do this for you and :ref:`find most of these texts <reins_texts_that_fit>`.

#. Look for these signs:

   .. list-table::
      :header-rows: 1

      * - What you see
        - What it means
      * - The text ends with ``...``, is cut off, or covers another widget.
        - There is not enough space for a longer text.
          Give it more space, or let it use several lines.
      * - The last ``]`` is missing, but there is space for it.
        - The buffer for the formatted text is too small.
      * - The text has no brackets.
        - It does not come from a text of Reins, so nobody can translate it.
          Define it with :c:macro:`REINS_TEXT_DEFINE`.
          Numbers and units, such as ``30 min``, can stay as they are.

The strings are constant data and need no RAM.
Do not enable this language in a product that you deliver.
