.. _reins_api:

Reins
#####

:ref:`reins` describes how the parts belong together.
Include all of them with ``#include <bridle/reins/reins.h>``.

Apps
****

.. doxygengroup:: reins_app
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_app_next()`

.. rubric:: Macros

- :c:macro:`REINS_APP_DEFINE`

.. rubric:: Structures

- :c:struct:`reins_app`
- :c:struct:`reins_no_state`

Pages
*****

.. doxygengroup:: reins_page
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_page_find()`
- :c:func:`reins_page_next()`

.. rubric:: Macros

- :c:macro:`REINS_PAGE_DEFINE`
- :c:macro:`REINS_PAGE_STATE_ALIGN`

.. rubric:: Structures

- :c:struct:`reins_page`
- :c:struct:`reins_page_context`

Texts
*****

.. doxygengroup:: reins_text
   :project: bridle

.. rubric:: Functions

- :c:func:`reins_text()`

.. rubric:: Macros

- :c:macro:`REINS_TEXT_DECLARE`
- :c:macro:`REINS_TEXT_DEFINE`

.. rubric:: Structures

- :c:struct:`reins_text`

Actions
*******

.. doxygengroup:: reins_action
   :project: bridle

.. rubric:: Macros

- :c:macro:`REINS_ACTION_PREVIOUS`
- :c:macro:`REINS_ACTION_NEXT`
- :c:macro:`REINS_ACTION_SELECT`
- :c:macro:`REINS_ACTION_BACK`
- :c:macro:`REINS_ACTION_HOME`
- :c:macro:`REINS_ACTION_PRODUCT`

Startup
*******

.. doxygengroup:: reins_startup
   :project: bridle

.. rubric:: Macros

- :c:macro:`REINS_STARTUP_DEFINE`

.. rubric:: Structures

- :c:struct:`reins_startup`
