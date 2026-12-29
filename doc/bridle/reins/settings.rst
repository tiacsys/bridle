.. _reins_settings_reference:

Settings
########

A setting is a value that the user selects and that Reins keeps.
The first one is the language.
:ref:`reins_change_language` shows how to use it.

Settings need :kconfig:option:`CONFIG_REINS_SETTINGS`, which needs :kconfig:option:`CONFIG_ZBUS`.
The functions are in ``<bridle/reins/language.h>``.

Values
******

Reins uses the tree ``reins/`` of the :external+zephyr:ref:`settings subsystem <settings_api>`.

.. list-table::
   :header-rows: 1
   :widths: 25 45 30

   * - Name
     - Value
     - Default
   * - ``reins/language``
     - code of a language as text without a terminating zero, such as ``de``, at most 15 characters
     - :kconfig:option:`CONFIG_REINS_LANGUAGE_DEFAULT`, which is ``en``

The user can only select a language with :kconfig:option:`CONFIG_REINS_LANGUAGE_SWITCHABLE`, which is the default with settings.
The image must have the default language, otherwise Reins stays off, see :ref:`reins_configuration_errors`.

Languages
*********

A language of the image has a code and its own name, for example ``de`` and ``Deutsch``.
With languages that change, English is always there.
Add another one with :c:macro:`REINS_LANGUAGE_DEFINE`, and list them with :c:func:`reins_language_next`.

A translation is :c:macro:`REINS_TRANSLATION_DEFINE`, and :c:func:`reins_text` returns the text in the current language.
Without a translation, it returns the English text.
|BRIDLE| has German with :kconfig:option:`CONFIG_REINS_LANGUAGE_DE`, see :ref:`reins_add_language`.

With a fixed language
*********************

With :kconfig:option:`CONFIG_REINS_LANGUAGE_FIXED`, the image has exactly one language, the one in :kconfig:option:`CONFIG_REINS_LANGUAGE_DEFAULT`.
This does not need :kconfig:option:`CONFIG_REINS_SETTINGS`.

* :c:func:`reins_text` returns the text in this language, or the English text if there is no translation.
* The build drops :c:macro:`REINS_LANGUAGE_DEFINE` and :c:macro:`REINS_TRANSLATION_DEFINE` for all other languages.
* :c:func:`reins_language_get` returns this language, and :c:func:`reins_language_next` lists only this one.
* :c:func:`reins_language_set` returns ``-ENOENT`` for all other languages, also for English.
* The channel :c:var:`reins_language_chan` and the shell commands ``reins language`` and ``reins preview`` do not exist.
  :c:macro:`REINS_PAGE_WATCH_LANGUAGE` and :c:macro:`REINS_LANGUAGE_LISTENER_DEFINE` add nothing to the image.

A change
********

:c:func:`reins_language_set` can be called from any thread.

* The new value applies at once, and the function does not wait for the storage.
* The visible page, the status bar and a visible dialog show the new texts, after a :term:`transition` has ended.
* Reins announces it on the ``zbus`` channel :c:var:`reins_language_chan`, on the :term:`UI thread`.
  Several fast changes can result in one message.
* The same value again gives no message.
* A code that the image does not have returns ``-ENOENT``, and nothing changes.

When Reins saves
****************

Reins saves with a storage, that is with :kconfig:option:`CONFIG_SETTINGS`, unless its back-end is :kconfig:option:`CONFIG_SETTINGS_NONE`.
Without a storage, a value lasts until the next restart.

* Reins saves after :kconfig:option:`CONFIG_REINS_SETTINGS_SAVE_DELAY`, 1 second by default.
  Changes within this time are saved as one, with the last value.
* A restart within this time loses the change.
  To save at once, call ``settings_save_subtree("reins")`` or ``settings_save()``.
* The first selection of the default language is saved, too.
  It then stays if a later firmware has another default.
* If a write fails, Reins tries 3 more times, and then logs an error.
  The next call of :c:func:`reins_language_set` tries again.

The write runs in a thread of its own with the lowest priority.
Thus neither the UI thread nor the caller waits for the flash.
The thread has a stack of :kconfig:option:`CONFIG_REINS_SETTINGS_STACK_SIZE` bytes.

.. note::

   On some devices, the flash driver stops all code while it writes, for example if the code runs from the same flash.
   Then the display also stops for this time.

When Reins loads
****************

Reins loads its tree on the UI thread, after the :term:`startup handlers <startup handler>` and before the first page opens.
It calls ``settings_subsys_init()`` and ``settings_load_subtree("reins")``.
It does not load the settings of other parts of the product.

* The storage must be ready at this time.
  For example, a startup handler can mount the file system for the back-end :kconfig:option:`CONFIG_SETTINGS_FILE`.
* If the product calls ``settings_load()`` later, the stored language replaces the current one.
  A value that is not saved yet stays.
* If the stored value is damaged, too long, or not a language of the image, Reins logs a warning.
  It uses the default, and does not change the stored value until somebody selects a language.
  A later firmware can then use it again.
* If the storage fails, Reins logs an error and starts with the default.
