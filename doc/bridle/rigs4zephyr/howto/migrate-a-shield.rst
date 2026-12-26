.. _rigs4zephyr_howto_migrate-a-shield:

Migrating a shield to rigs
==========================

This page describes how to replace an existing shield with a
:term:`shield template`, while ``west build --shield`` keeps working for some
time. To write the template itself, see
:ref:`rigs4zephyr_tutorials_write-a-shield-template`.

The layout
----------

The old and the new shield live side by side, each in a folder of its own:

.. list-table::
   :header-rows: 1

   * - Folder
     - Content
   * - ``boards/shields/<name>``
     - the **new** shield: the ``.shield`` files, ``shield.yml``, Kconfig, and
       the documentation of the hardware
   * - ``boards/shields/<name>_legacy``
     - the **old** shield: the overlays, their ``shield.yml`` and Kconfig, and
       one short page that is marked as deprecated
   * - ``tests/shields/<name>``
     - the tests of the new shield
   * - ``tests/shields/<name>_legacy``
     - the tests of the old shield, unchanged

References only point from the old shield to the new one. Nothing outside the
``_legacy`` folders mentions an old shield, its folder or its Kconfig symbols.
**Removing the old shield then means deleting its** ``_legacy`` **folders, and
nothing else.**

The steps
---------

#. Move the old shield to ``boards/shields/<name>_legacy``, and its tests to
   ``tests/shields/<name>_legacy``. Do not rename the shields themselves, so
   that existing build commands still work.
#. Move the documentation of the hardware back to ``boards/shields/<name>``:
   pictures, module pages, tables. In the old folder, keep one page on how to
   use the old shields. It says that they are deprecated and links to the new
   page.
#. Add the new shield. Its name and its Kconfig symbol have to differ from the
   old ones, because Zephyr cannot tell two shields with the same name apart.
#. Describe on the new page how to use the module in a rig. Do not list there
   which drivers to enable: that belongs in the ``_defconfig`` file of a rig.
#. Add a build test that checks the module in the final devicetree. Write the
   expected pins into the test, and do not take them from the socket.
   Otherwise, the test does not notice a mistake in the socket.
#. Change everything that still refers to the old shield, such as board pages
   and samples.

The test ``scripts/rigc/tests/integration/test_legacy_shields.py`` finds the
references that are left. It takes the names from the ``shield.yml`` files in the
``_legacy`` folders, so there is nothing to register. Its list ``KNOWN`` holds
the exceptions and may only get shorter.

An example
----------

The Grove button modules were migrated this way. The new shields are in
:bridle_file:`boards/shields/grove_btn`, and :ref:`grove_button_shield` is their
page. Their tests are in :bridle_file:`tests/shields/grove_btn`.
