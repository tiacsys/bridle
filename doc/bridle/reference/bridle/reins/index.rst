.. _reins_api:

Reins
#####

:ref:`reins` describes how the parts belong together.
``#include <bridle/reins/reins.h>`` contains everything that an app needs.
Only backends have headers of their own.

Apps
****

.. doxygengroup:: reins_app
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_app_next()`

.. rubric:: Macros

- :c:macro:`REINS_APP_DECLARE`
- :c:macro:`REINS_APP_DEFINE`

.. rubric:: Structures

- :c:struct:`reins_app`
- :c:struct:`reins_no_state`

Pages
*****

.. doxygengroup:: reins_page
   :project: bridle

:ref:`reins_data_updates` describes how a page watches a channel.

.. rubric:: Functions

- :c:func:`reins_page_find()`
- :c:func:`reins_page_next()`

.. rubric:: Macros

- :c:macro:`REINS_APP_STATE`
- :c:macro:`REINS_PAGE_DEFINE`
- :c:macro:`REINS_PAGE_STATE_ALIGN`
- :c:macro:`REINS_PAGE_WATCH`

.. rubric:: Structures

- :c:struct:`reins_page`
- :c:struct:`reins_page_context`

Navigation
**********

.. doxygengroup:: reins_navigation
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_open()`
- :c:func:`reins_replace()`
- :c:func:`reins_back()`
- :c:func:`reins_home()`
- :c:func:`reins_needs_back_button()`

Texts
*****

.. doxygengroup:: reins_text
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_text()`
- :c:func:`reins_text_plural()`

.. rubric:: Macros

- :c:macro:`REINS_TEXT_DECLARE`
- :c:macro:`REINS_TEXT_DEFINE`
- :c:macro:`REINS_TEXT_PLURAL_DECLARE`
- :c:macro:`REINS_TEXT_PLURAL_DEFINE`

.. rubric:: Structures

- :c:struct:`reins_text`
- :c:struct:`reins_text_plural`

.. rubric:: Enumerations

- :c:enum:`reins_plural_form`

Icons
*****

:ref:`reins_add_icon` describes how the build makes them.

.. doxygengroup:: reins_icon
   :project: bridle

.. rubric:: Structures

- :c:struct:`reins_icon`

.. rubric:: Enumerations

- :c:enum:`reins_icon_size`

Assets
******

:ref:`reins_add_picture` describes how a page uses them, and how they come from files.

.. doxygengroup:: reins_asset
   :project: bridle

.. rubric:: Structures

- :c:struct:`reins_asset`

.. rubric:: Macros

- :c:macro:`REINS_ASSETS`

Language
********

:ref:`reins_settings_reference` describes when the value is saved and loaded.

.. doxygengroup:: reins_language
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_language_set()`
- :c:func:`reins_language_get()`
- :c:func:`reins_language_find()`
- :c:func:`reins_language_next()`
- :c:func:`reins_is_language_chan()`
- :c:func:`reins_translation_plural_find()`

.. rubric:: Macros

- :c:macro:`REINS_LANGUAGE_CODE_MAX`
- :c:macro:`REINS_LANGUAGE_DEFINE`
- :c:macro:`REINS_PAGE_WATCH_LANGUAGE`
- :c:macro:`REINS_LANGUAGE_LISTENER_DEFINE`
- :c:macro:`REINS_TRANSLATION_PLURAL_DEFINE`

.. rubric:: Type definitions

- :c:type:`reins_plural_rule_t`

.. rubric:: Structures

- :c:struct:`reins_language`
- :c:struct:`reins_language_msg`
- :c:struct:`reins_plural_forms`
- :c:struct:`reins_translation_plural`

Actions
*******

The devicetree can use the codes, too, with ``#include <bridle/dt-bindings/reins/action.h>``.

.. doxygengroup:: reins_action
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_action_name()`
- :c:func:`reins_can()`

.. rubric:: Macros

- :c:macro:`REINS_ACTION_DEFINE`
- :c:macro:`REINS_ACTION_PREVIOUS`
- :c:macro:`REINS_ACTION_NEXT`
- :c:macro:`REINS_ACTION_UP`
- :c:macro:`REINS_ACTION_DOWN`
- :c:macro:`REINS_ACTION_LEFT`
- :c:macro:`REINS_ACTION_RIGHT`
- :c:macro:`REINS_ACTION_SELECT`
- :c:macro:`REINS_ACTION_BACK`
- :c:macro:`REINS_ACTION_HOME`
- :c:macro:`REINS_ACTION_PRODUCT`

.. rubric:: Structures

- :c:struct:`reins_action`

Startup
*******

.. doxygengroup:: reins_startup
   :project: bridle

.. rubric:: Macros

- :c:macro:`REINS_STARTUP_DEFINE`

.. rubric:: Structures

- :c:struct:`reins_startup`

Status bar
**********

:ref:`reins_status_bar_reference` describes how it works, and :ref:`reins_add_status_item` shows the steps for an item.

.. doxygengroup:: reins_status_bar
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_status_bar_refresh()`
- :c:func:`reins_status_bar_refresh_later()`

.. rubric:: Macros

- :c:macro:`REINS_STATUS_ITEM_DEFINE`
- :c:macro:`REINS_STATUS_ITEM_WATCH`

.. rubric:: Structures

- :c:struct:`reins_status_item`

Layouts
*******

``#include <bridle/reins/layout.h>``

:ref:`reins_layouts` describes how they work.

.. doxygengroup:: reins_layout
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_layout_list()`
- :c:func:`reins_layout_content()`
- :c:func:`reins_layout_plain()`

Buckles
*******

``#include <bridle/reins/buckles/buckles.h>``

The option :kconfig:option:`CONFIG_BUCKLES` enables the library, and the layouts select it.

.. doxygengroup:: buckles
   :project: bridle

List
====

.. doxygengroup:: buckle_list
   :project: bridle

.. rubric:: Functions

- :c:func:`buckle_list_create()`
- :c:func:`buckle_list_add()`
- :c:func:`buckle_list_set_value()`

.. rubric:: Structures

- :c:struct:`buckle_row`

Button bar
==========

.. doxygengroup:: buckle_button_bar
   :project: bridle

.. rubric:: Functions

- :c:func:`buckle_button_bar_create()`

.. rubric:: Structures

- :c:struct:`buckle_button`
- :c:struct:`buckle_button_bar`

.. rubric:: Macros

- :c:macro:`BUCKLE_BUTTON_BAR_MAX`

Backend
*******

.. doxygengroup:: reins_backend
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_backend_action()`
- :c:func:`reins_status_item_next()`

.. rubric:: Structures

- :c:struct:`reins_backend`
- :c:struct:`reins_element`
- :c:struct:`reins_fit_finding`
- :c:struct:`reins_status`

.. rubric:: Enumerations

- :c:enum:`reins_element_kind`
- :c:enum:`reins_fit_problem`

.. rubric:: Type definitions

- :c:type:`reins_element_cb_t`
- :c:type:`reins_fit_cb_t`

LVGL backend
************

``#include <bridle/reins/backends/lvgl.h>``

.. doxygengroup:: reins_backend_lvgl
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_lvgl_container()`
- :c:func:`reins_lvgl_color()`
- :c:func:`reins_lvgl_font()`
- :c:func:`reins_lvgl_spacing()`
- :c:func:`reins_lvgl_has_memory()`

.. rubric:: Enumerations

- :c:enum:`reins_lvgl_color_role`
- :c:enum:`reins_lvgl_font_role`
- :c:enum:`reins_lvgl_spacing_role`

LVGL status bar
***************

``#include <bridle/reins/backends/lvgl_status_bar.h>``

.. doxygengroup:: reins_lvgl_status_bar
   :project: bridle

.. rubric:: Structures

- :c:struct:`reins_lvgl_status_bar`

.. rubric:: Variables

- :c:var:`reins_lvgl_status_bar`

LVGL themes
***********

``#include <bridle/reins/backends/lvgl_theme.h>``

.. doxygengroup:: reins_lvgl_theme
   :project: bridle

.. rubric:: Structures

- :c:struct:`reins_lvgl_theme`

.. rubric:: Functions

- :c:func:`reins_lvgl_contrast()`
- :c:func:`reins_lvgl_check_contrast()`
- :c:func:`reins_lvgl_check_picture_contrast()`

.. rubric:: Variables

- :c:var:`reins_lvgl_theme`
- :c:var:`reins_lvgl_chestnut_fonts`

.. rubric:: Macros

- :c:macro:`REINS_LVGL_RGB`

Dummy backend
*************

.. doxygengroup:: reins_backend_dummy
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_dummy_sync()`
- :c:func:`reins_dummy_visible()`
- :c:func:`reins_dummy_action()`
- :c:func:`reins_dummy_focus_set()`
- :c:func:`reins_dummy_focus_get()`
- :c:func:`reins_dummy_status_bar()`
