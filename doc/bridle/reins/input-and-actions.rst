.. _reins_input_and_actions:

Input events and actions
########################

One device has two buttons, another one a keypad, a knob or a joystick.
An app should not have to know.
Therefore Reins divides this into two steps: an input event says what happened to an input device, and an :term:`action` says what the user wants.

From the input device to the page
*********************************

#. A driver reports an input event, for example that the key with the code ``INPUT_KEY_DOWN`` is pressed.
#. The devicetree maps the code to an action, for example :c:macro:`REINS_ACTION_DOWN`.
#. The action waits for the :term:`UI thread`.
#. If the user is editing a value, the element that has the :term:`focus` receives the action.
#. Otherwise Reins asks the visible page, with its ``action`` callback.
#. If the page returns ``false``, Reins does what the action usually means.

A button triggers its action when it is pressed, and nothing happens when it is released.
A knob triggers one action for each step, and an analog joystick one each time it is pushed to a side.

If one action opens another page, the next action already goes to the new page.
So nothing gets lost if the user is faster than the display.
Only :kconfig:option:`CONFIG_REINS_INPUT_QUEUE_SIZE` actions can wait.
If there are more, Reins drops those that move the focus or change a value, and writes a warning to the log.
Select, back, home and the actions of a product are only dropped if there is nothing else left to drop.

What the actions mean
*********************

.. list-table::
   :header-rows: 1

   * - Action
     - Usually
     - While the user edits a value
   * - previous, next
     - moves the focus to the previous or next element
     - makes the value smaller or larger
   * - up, down, left, right
     - moves the focus to the nearest element on that side, or scrolls the page up or down if there is none
     - goes to the element, which decides what it means
   * - select
     - uses the element, or starts editing its value
     - ends editing
   * - back
     - goes to the previous page
     - ends editing
   * - home
     - goes to the home page
     - goes to the home page

There are two ways to move, because input devices differ:

* A joystick or arrow keys have four directions.
* A knob or a few buttons only have two, and these are previous and next.

Neither way is better, and a product can use both.
Together with select, each of them reaches every element.
There is one difference: a long page that contains only text scrolls with up and down, but not with previous and next.

Editing works the same with all input devices.
A slider becomes larger with right, up and next.
Some elements are quicker to use with four directions: in a spinbox, up and down change a digit, and left and right select another one.
With previous and next, select goes to the next digit instead.
Some elements have more than one value or button inside.
Select then uses the inner one, and only back ends editing.

Back does not undo a change that has already taken effect.
A slider keeps its new value, while a list that is open closes and keeps its old entry.

Actions of a product start at :c:macro:`REINS_ACTION_PRODUCT`.
Reins only passes them on to the page, they have no usual meaning.

The focus
*********

The focus follows the structure of the page, that is, which element is in which container.

Previous and next go through the elements of one container after the other, and start again after the last one.
In a simple page, this is the order in which the page creates them.

A direction goes to the nearest element on that side, and prefers one in the same row or column.
Reins first looks in the container of the current element, and then in the one around it.
So put elements that belong together into the same container.
If two elements cover each other, their centers decide which one is on which side.
If there is no element on that side, the focus stays where it is, and up and down scroll the page.

If an element is not visible, the page scrolls to it.
When the user goes back to a page, the focus is where it was before.
If the page has fewer elements now, it is on the last one.

The :term:`theme` decides how the user sees the focus.
In Chestnut, it is a frame, which has another color while the user edits a value.

You do not have to do anything for this.
To put another element first, call ``lv_group_focus_obj()`` in ``open``.

Touch
*****

A touch says where, not only what.
It goes directly to the element below the finger, without an action, and needs no mapping.

On a device with both, a visible focus would only distract while somebody uses the touch panel.
Reins hides it when the user touches the display.
The next action that moves the focus or selects something then only shows it again, so that nobody uses an element by accident.
Without a touch panel, the focus is always visible.

Nobody can trigger back or home by touching an empty part of the display.
So a page needs a button for it if the device has no key.
The :ref:`layouts <reins_layouts>` add this button if it is necessary.

Why not the drivers of Zephyr
*****************************

Zephyr can also connect input devices directly to LVGL, and many shields in |BRIDLE| are prepared for that.
Then the page and the navigation would not see what the user does: back would have no meaning, and there would be no actions for a product.
So Reins switches these drivers off by default, :kconfig:option:`CONFIG_LV_Z_KEYPAD_INPUT`, :kconfig:option:`CONFIG_LV_Z_BUTTON_INPUT` and :kconfig:option:`CONFIG_LV_Z_ENCODER_INPUT`.
The shield :ref:`waveshare_pico_lcd_1_3` already contains a mapping for Reins.
Others are not prepared for it yet, see :ref:`reins_map_buttons`.
