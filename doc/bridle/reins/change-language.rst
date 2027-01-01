.. _reins_change_language:

Let the user change the language
################################

This guide shows how to offer more than one language, and how to keep the selection of the user.
The pages then show the texts in this language, see :ref:`reins_add_language` for the translations.
A product with only one language does not need this, see :ref:`reins_fixed_language`.

#. Enable the settings and ``zbus`` in :file:`prj.conf`:

   .. code-block:: cfg

      CONFIG_REINS_SETTINGS=y
      CONFIG_ZBUS=y

#. To keep the language over a restart, enable a storage for the settings, for example NVS:

   .. code-block:: cfg

      CONFIG_SETTINGS=y
      CONFIG_FLASH=y
      CONFIG_FLASH_MAP=y
      CONFIG_NVS=y

   The board needs a partition with the label ``storage_partition``, or the chosen node ``zephyr,settings-partition``.
   Not every board has one, see :external+zephyr:ref:`settings_api`.

#. Add the languages of the image to one C file:

   .. literalinclude:: ../../../tests/subsys/reins/settings/src/main.c
      :language: c
      :start-at: REINS_LANGUAGE_DEFINE(pt_BR
      :end-at: REINS_LANGUAGE_DEFINE(de

#. Call :c:func:`reins_language_set` where the user selects a language, for example after a click:

   .. code-block:: c

      (void)reins_language_set("de");

#. To show the current language on a page, read it with :c:func:`reins_language_get`.
   If the page must follow later changes, let it :term:`watch` the language:

   .. code-block:: c

      REINS_PAGE_WATCH_LANGUAGE(setup, language);

#. To list the languages, call :c:func:`reins_language_next` until it returns ``NULL``.

In the simulator, the :ref:`shell command <reins_shell_commands>` ``reins language`` shows and selects the language.
With the option ``--flash=<file>``, :file:`zephyr.exe` keeps the flash in a file, so you can test a restart:

.. code-block:: console

   $ build/zephyr/zephyr.exe --flash=flash.bin

All names, defaults and rules are in :ref:`reins_settings_reference`.
