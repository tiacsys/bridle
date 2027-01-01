.. _reins_configuration_errors:

Configuration errors
####################

Two apps with the same name, two pages of an app with the same name, two actions with the same name, and a page without its app do not link.
The message of the linker contains the name, for example ``multiple definition of `_reins_app_bake'``.

Reins checks the rest when the device starts.
If it finds an error, it stays off and the rest of the firmware keeps running.
The log lists all errors:

.. list-table::
   :header-rows: 1

   * - Message
     - Solution
   * - ``CONFIG_REINS_HOME is not set``
     - Select a home page, or enable the :term:`launcher` with :kconfig:option:`CONFIG_REINS_APP_LAUNCHER`.
   * - ``Home page bake/start does not exist``
     - Correct :kconfig:option:`CONFIG_REINS_HOME`, or enable the app that the page belongs to.
   * - ``Default page bake/start does not exist``
     - Correct the third parameter of :c:macro:`REINS_APP_DEFINE`, or define the page.
   * - ``Page bake/timer does not exist, but its app needs it``
     - If ``CONFIG_BAKE_PAGE_TIMER_CUSTOM`` is enabled, define the page in your product, or select another version, see :ref:`reins_page_versions`.
       If not, the app does not compile the selected version, or ``page-name`` in its :file:`Kconfig` is wrong.
   * - ``Page bake/main has no open callback``
     - Add ``.open`` to :c:macro:`REINS_PAGE_DEFINE`.
   * - ``App bake has no title`` or ``Page bake/main has no title``
     - Define a title with :c:macro:`REINS_TEXT_DEFINE`, the second or third parameter must not be ``NULL``.
   * - ``Page bake/main watches a channel, but has no update callback``
     - Add ``.update`` to :c:macro:`REINS_PAGE_DEFINE`, see :ref:`reins_data_updates`.
   * - ``Default language fr does not exist``
     - Correct :kconfig:option:`CONFIG_REINS_LANGUAGE_DEFAULT`, or add the language with :c:macro:`REINS_LANGUAGE_DEFINE`.
   * - ``The translation of left into de has other format conversions than the English text``
     - Use the same conversions in the same order, such as ``%d``, see :ref:`reins_add_language`.
   * - ``The form "one" of minutes in de has other format conversions than the English text``
     - Use the conversions of the English text for all numbers, in the same order.
       Only the last ones can be missing, see :ref:`reins_text_with_number`.
   * - ``Text minutes has no form "other"``
     - Give :c:macro:`REINS_TEXT_PLURAL_DEFINE` the English text for all other numbers, not ``NULL``.
   * - ``The form "other" of minutes in de is missing, or has other format conversions than the English text``
     - Add ``.other`` to :c:macro:`REINS_TRANSLATION_PLURAL_DEFINE`, with all conversions of the English text.
   * - ``Actions door and light have the same code 0x1000``
     - Give one of them another number, see :c:macro:`REINS_ACTION_DEFINE`.

One error does not keep Reins off, but it means that a :term:`service` may not work:

.. list-table::
   :header-rows: 1

   * - Message
     - Solution
   * - ``zbus never calls observer 0x5410 of channel 0x53c4, rename the channel``
     - The name of the channel is the beginning of the name of another one.
       Find the channel by its address in the map file, and see :ref:`reins_data_updates`.
