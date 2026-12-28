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
   * - ``Page bake/main has no open callback``
     - Add ``.open`` to :c:macro:`REINS_PAGE_DEFINE`.
   * - ``App bake has no title`` or ``Page bake/main has no title``
     - Define a title with :c:macro:`REINS_TEXT_DEFINE`, the second or third parameter must not be ``NULL``.
   * - ``Actions door and light have the same code 0x1000``
     - Give one of them another number, see :c:macro:`REINS_ACTION_DEFINE`.
