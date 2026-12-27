.. _reins_map_buttons:

Map input devices to actions
############################

A device has buttons, a keypad, a knob or a joystick, and you want to operate the apps with them.
The devicetree says what each of them means.
The apps do not need a change.

This guide starts with a single button that leads to the home page.
It assumes that Zephyr already knows the button, usually as a child of a ``gpio-keys`` node with a ``zephyr,code``.

A home button
*************

#. Add a node to the devicetree overlay of your application:

   .. code-block:: devicetree

      #include <bridle/dt-bindings/reins/action.h>
      #include <zephyr/dt-bindings/input/input-event-codes.h>

      / {
              reins-actions {
                      compatible = "bridle,reins-actions";
                      input = <&gpio_keys>;
                      key-codes = <INPUT_KEY_A>;
                      key-actions = <REINS_ACTION_HOME>;
              };
      };

   ``key-codes`` contains the code of the button, ``key-actions`` the :term:`action` for it.
   Without ``input``, the node listens to all input devices.

#. Build the application.
   :kconfig:option:`CONFIG_REINS_INPUT` is enabled by itself, because the devicetree contains the node.

All pages of all apps now have a home button.

More buttons
************

Add more pairs, the first code belongs to the first action and so on:

.. code-block:: devicetree

   key-codes = <INPUT_KEY_A INPUT_KEY_B INPUT_KEY_X INPUT_KEY_Y>;
   key-actions = <REINS_ACTION_PREVIOUS REINS_ACTION_NEXT
                  REINS_ACTION_SELECT REINS_ACTION_BACK>;

Three buttons are enough to use every app: previous, next and select.
A way to go back is useful, too, because not every page has a button for it.

Arrow keys, or a joystick that consists of switches, are buttons as well.
Give them the four directions:

.. code-block:: devicetree

   key-codes = <INPUT_KEY_UP INPUT_KEY_DOWN INPUT_KEY_LEFT INPUT_KEY_RIGHT>;
   key-actions = <REINS_ACTION_UP REINS_ACTION_DOWN
                  REINS_ACTION_LEFT REINS_ACTION_RIGHT>;

:ref:`reins_input_and_actions` explains the difference between next and down.

A knob
******

A knob reports steps on a relative axis.
Each axis has two actions, first the one for negative steps, then the one for positive steps:

.. code-block:: devicetree

   knob-actions {
           compatible = "bridle,reins-actions";
           input = <&qdec>;
           rel-codes = <INPUT_REL_WHEEL>;
           rel-actions = <REINS_ACTION_PREVIOUS REINS_ACTION_NEXT>;
   };

If it turns the wrong way, swap the two actions.
If you can also press the knob, that is a normal button.

An analog joystick
******************

An analog joystick reports its position on two absolute axes.
Each axis has two actions as well, and the two positions at which they are triggered:

.. code-block:: devicetree

   joystick-actions {
           compatible = "bridle,reins-actions";
           input = <&analog_axis>;
           abs-codes = <INPUT_ABS_X INPUT_ABS_Y>;
           abs-actions = <REINS_ACTION_LEFT REINS_ACTION_RIGHT
                          REINS_ACTION_UP REINS_ACTION_DOWN>;
           abs-low = <64 64>;
           abs-high = <192 192>;
   };

At ``abs-low`` and below, the first action is triggered, at ``abs-high`` and above the second one.
For the next action, the joystick first has to go back to the middle half between the two.

So choose the values around the rest position.
In this example, the axes go from 0 to 255, and the joystick rests at about 128.
It is ready for the next action between 96 and 160.
If the rest position is outside of that range, each side works only once.

``input`` is mandatory here, because a touch panel reports its position on the same axes.

Two actions for one button
**************************

With few buttons, a long press can have an action of its own.
Zephyr has a node for that, which turns one code into two others:

.. code-block:: devicetree

   longpress: longpress {
           compatible = "zephyr,input-longpress";
           input = <&gpio_keys>;
           input-codes = <INPUT_KEY_A>;
           short-codes = <INPUT_KEY_ENTER>;
           long-codes = <INPUT_KEY_BACK>;
           long-delay-ms = <700>;
   };

   reins-actions {
           compatible = "bridle,reins-actions";
           input = <&longpress>;
           key-codes = <INPUT_KEY_ENTER INPUT_KEY_BACK>;
           key-actions = <REINS_ACTION_SELECT REINS_ACTION_BACK>;
   };

An action of your product
*************************

A button can also mean something that only your product knows, for example to open the door.

#. Give the action a number, in a header without C code:

   .. code-block:: c

      #include <bridle/dt-bindings/reins/action.h>

      #define OVEN_ACTION_DOOR (REINS_ACTION_PRODUCT + 0)

#. Give it a name, in a C file:

   .. code-block:: c

      REINS_ACTION_DEFINE(oven_door, OVEN_ACTION_DOOR);

#. Use ``OVEN_ACTION_DOOR`` in ``key-actions`` like any other action.

#. Handle it in the pages that support it:

   .. code-block:: c

      static bool bake_main_action(struct reins_page_context *ctx, reins_action_t action)
      {
              if (action == OVEN_ACTION_DOOR) {
                      door_open();
                      return true;
              }

              return false;
      }

      REINS_PAGE_DEFINE(bake, main, &bake_title, struct bake_main_state,
                        .open = bake_main_open, .action = bake_main_action);

Only the visible page receives the action.
If the button has to work always, handle its input event in a service instead.

An action that depends on the page
**********************************

Each page has one ``action`` callback, which is fixed at build time.
It receives the state of the page, so it can react differently each time.
In this example, back asks first while the oven is baking:

.. code-block:: c

   static bool bake_main_action(struct reins_page_context *ctx, reins_action_t action)
   {
           struct bake_main_state *state = ctx->state;

           if (state->baking && action == REINS_ACTION_BACK) {
                   ask_to_stop(state);
                   return true;
           }

           return false;
   }

With ``true``, the page has handled the action, and Reins does nothing else.
With ``false``, Reins does what the action usually means.
A page never receives home, so the user can always leave it.

If an input device has no effect
********************************

* Check that the event arrives, with :kconfig:option:`CONFIG_INPUT_EVENT_DUMP`.
* Look at the start of the log.
  Reins writes a warning if a code is there twice, or if no app defines the action.
* Use the input device and look at the log.
  It contains each action that arrives, for example ``Action back``.

:ref:`reins_input_and_actions` explains what happens after that.
