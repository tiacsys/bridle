.. _reins_page_versions:

Offer several versions of a page
################################

Products can need different versions of the same page, for example with a slider or with buttons.
With a Kconfig template, a product selects one of them, or brings a page of its own.

This guide uses the page ``oven/timer`` of the :ref:`oven sample <reins-oven-sample>`.
It sets the baking time with a slider or with buttons.
With touch, a button that the user holds goes on, but a key or an encoder makes one step for each press.

Add a version
*************

#. List the versions in a choice, and include the template after it.
   The names follow the scheme ``<APP>_PAGE_<PAGE>_<VERSION>``:

   .. literalinclude:: ../../../samples/reins/oven/Kconfig
      :language: kconfig
      :start-after: subsys/reins/Kconfig.template.app
      :end-before: app := MONITOR

   This part comes after the template of the app.
   The template adds the version ``CUSTOM`` to the choice.
   The first version is the default.
   ``page-name`` is the name of the page in the code, with the name of the app.

#. Put each version into a file of its own, and compile only the selected one:

   .. literalinclude:: ../../../samples/reins/oven/CMakeLists.txt
      :language: cmake
      :start-at: # With CONFIG_OVEN_PAGE_TIMER_CUSTOM
      :end-at: CONFIG_OVEN_PAGE_TIMER_SLIDER

   Every version defines the same page with :c:macro:`REINS_PAGE_DEFINE`, here ``oven/timer``.
   Compare :bridle_file:`samples/reins/oven/src/pages/timer_slider.c` and :bridle_file:`samples/reins/oven/src/pages/timer_buttons.c`.

#. Move what all versions share into files that are always compiled:

   * the :ref:`app state <reins_app_state>` and its rules, here :bridle_file:`samples/reins/oven/src/oven_app.c`
   * the decisions of the page, here the presenter :bridle_file:`samples/reins/oven/src/pages/timer_presenter.c`, see :ref:`reins_app_structure`
   * the texts that have a translation.
     The translations are in the image with each version, and without the text, the image does not link.

A product selects a version in its :file:`prj.conf`, for example with ``CONFIG_OVEN_PAGE_TIMER_BUTTONS=y``.

What stays the same
*******************

Other pages, services and tests must not notice which version is in the image:

.. list-table::
   :header-rows: 1
   :widths: 50 50

   * - The same in all versions
     - Free
   * - Name of the page and its arguments
     - Widgets, layout and order of the focus
   * - Changes of the app state, only with the functions of the app
     - How the user makes such a change
   * - Decisions, such as when to ask
     - The type of the :term:`page state`
   * - Ids that the stories read, here ``baking-time`` and ``start``
     - All other ids

Test all versions
*****************

Run the same stories for each version.
Only the steps that operate the free part are different, so put them into a resource file for each version.
The sentence stays the same, because it says what the user wants.
Choose values that all versions can reach: above 10 minutes, the buttons only reach multiples of 5 minutes.

.. literalinclude:: ../../../samples/reins/oven/stories/timer_slider.resource
   :language: robotframework
   :caption: timer_slider.resource
   :start-at: The cook sets the baking time
   :end-before: The cook can go on

.. literalinclude:: ../../../samples/reins/oven/stories/timer_buttons.resource
   :language: robotframework
   :caption: timer_buttons.resource
   :start-at: The cook sets the baking time
   :end-before: The cook can go on

A variable in the stories selects the file:

.. literalinclude:: ../../../samples/reins/oven/stories/baking.robot
   :language: robotframework
   :start-at: Resource         timer_
   :end-at: Resource         timer_

.. literalinclude:: ../../../samples/reins/oven/stories/baking.robot
   :language: robotframework
   :start-at: *** Variables ***
   :end-before: *** Test Cases ***

In :file:`tests.yaml`, set the variable together with the version:

.. literalinclude:: ../../../samples/reins/oven/tests.yaml
   :language: yaml
   :start-at: bridle.sample.reins.oven.stories.buttons:
   :end-before: bridle.sample.reins.oven.stories.monitor:
   :dedent: 2

Bring a page of the product
***************************

A product can replace the page without a change to the app:

#. Select ``CUSTOM``:

   .. code-block:: cfg

      CONFIG_OVEN_PAGE_TIMER_CUSTOM=y

#. Define the page in the code of the product, with the names of the app and the page:

   .. literalinclude:: ../../../tests/subsys/reins/oven_logic/src/custom_timer.c
      :language: c
      :start-at: static int timer_open
      :end-before: static int timer_update

   .. literalinclude:: ../../../tests/subsys/reins/oven_logic/src/custom_timer.c
      :language: c
      :start-at: REINS_PAGE_DEFINE(oven, timer
      :end-at: REINS_PAGE_WATCH(oven, timer

   This page is from a test, so it has actions instead of widgets.
   It uses the presenter of the app, and therefore also defines the functions of the view, such as ``timer_view_show_minutes()``.

For an app in a module of its own, put :c:macro:`REINS_APP_DECLARE` and the presenter into public headers, as in :bridle_file:`tests/subsys/reins/external_app`.

If the page is missing, Reins reports its name when the device starts, see :ref:`reins_configuration_errors`.
