.. _app_build_system:

Build and configuration system
##############################

.. contents::
   :local:
   :depth: 2

The |BRIDLE| build and configuration system is based on the one from the
|ZEPHYR|, with some additions.

Zephyr's build and configuration system
***************************************

Zephyr's build and configuration system uses the following building blocks
as a foundation:

* CMake, the cross-platform build system generator.
* Kconfig, a powerful configuration system also used in the Linux kernel.
* Devicetree, a hardware description language that is used to describe the
  hardware that |BRIDLE| is to run on.

Since the build and configuration system used by |BRIDLE| comes from the
|ZEPHYR|, references to the original |ZEPHYR| documentation are provided here
in order to avoid duplication. See the following links for information about
the different building blocks mentioned above:

* :external+zephyr:ref:`application` is a complete guide to application
  development with Zephyr, including the build and configuration system.
* :external+zephyr:ref:`cmake-details` describes in-depth the usage of CMake
  for Zephyr-based applications.
* :external+zephyr:ref:`application-kconfig` contains a guide for Kconfig
  usage in applications.
* :external+zephyr:ref:`set-devicetree-overlays` explains how to use devicetree
  and its overlays to customize an application's devicetree.

|BRIDLE| additions
******************

|BRIDLE| adds some functionality on top of the |ZEPHYR| build and configuration
system. Those additions are automatically included into the |ZEPHYR| build
system using a :external+zephyr:ref:`cmake_build_config_package`.

You must be aware of these additions when you start writing your own
Bridle applications.

* |BRIDLE| provides an additional set of :file:`*.cmake` module files that
  are automatically included when using the |ZEPHYR| CMake package in the
  :file:`CMakeLists.txt` file of your application::

    find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})

  Also it is possible and the **default use case** to using the
  Bridle CMake package (that automatically includes the |ZEPHYR|)
  in the :file:`CMakeLists.txt` file of your application::

    find_package(Bridle REQUIRED HINTS $ENV{BRIDLE_BASE})

* |BRIDLE| allows you to
  :ref:`create custom build type files <gs_modifying_build_types>` instead
  of using a single :file:`prj.conf` file.

.. * The |BRIDLE| build system extends Zephyr's with support for multi-image builds.
..   You can find out more about these in the :ref:`ug_multi_image` section.
.. * |BRIDLE| adds a partition manager, responsible for partitioning the available flash memory.

.. _app_build_system_subsys_templates:

Kconfig templates for subsystems
********************************

Most subsystems need the same basic options. |BRIDLE| provides two Kconfig
templates for them, so that these options have the same names and the same
behavior everywhere:

* :bridle_file:`subsys/Kconfig.template.subsystem` defines the init priority,
  the switch for the shell commands and the log level.
* :bridle_file:`subsys/Kconfig.template.subsystem_thread` defines the stack
  size and the priority of a thread. Use it only for a subsystem that has a
  thread of its own.

A subsystem defines its own switch, sets its name and includes the templates.
This is an example for a subsystem in the folder :file:`subsys/foo`:

.. code-block:: kconfig

   menuconfig FOO
       bool "Foo"

   subsys := FOO
   subsys-str := Foo
   rsource "../Kconfig.template.subsystem"
   rsource "../Kconfig.template.subsystem_thread"

This defines the following options. They only exist when ``CONFIG_FOO`` is enabled:

.. list-table::
   :header-rows: 1

   * - Option
     - Default
     - Needs
   * - ``CONFIG_FOO_INIT_PRIORITY``
     - ``CONFIG_APPLICATION_INIT_PRIORITY``
     -
   * - ``CONFIG_FOO_SHELL``
     - disabled
     - ``CONFIG_SHELL``
   * - ``CONFIG_FOO_LOG_LEVEL``
     - ``CONFIG_LOG_DEFAULT_LEVEL``
     - ``CONFIG_LOG``
   * - ``CONFIG_FOO_THREAD_STACK_SIZE``
     - 1024
     - thread template
   * - ``CONFIG_FOO_THREAD_PRIORITY``
     - 10
     - thread template

To set the log level, use the options of Zephyr's log template, for example
``CONFIG_FOO_LOG_LEVEL_DBG``.

If a default does not fit, define the option with another one before the
template is included. The ``if`` is necessary, otherwise the option also exists
when the subsystem is disabled:

.. code-block:: kconfig

   if FOO

   config FOO_SHELL
       default y if SHELL

   config FOO_THREAD_STACK_SIZE
       default 2048

   endif

The conditions of the template do not apply to these lines. That is why
``CONFIG_FOO_SHELL`` needs ``if SHELL`` here.

Another Zephyr module includes the templates through the variable
``ZEPHYR_BRIDLE_MODULE_DIR``. It does not depend on the name of the folder that
contains |BRIDLE|:

.. code-block:: kconfig

   source "$(ZEPHYR_BRIDLE_MODULE_DIR)/subsys/Kconfig.template.subsystem"
