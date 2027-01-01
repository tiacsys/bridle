.. _reins_add_status_item:

Add a status bar item
#####################

The :term:`status bar` can show a short text on every page, for example that the lamp is on.
Any part of the product can add such an item, it does not have to be an app.
Most of the code on this page is from :ref:`reins-launcher-sample`.

Define the item
***************

#. Write a function that returns the text, or ``NULL`` to hide the item:

   .. literalinclude:: ../../../samples/reins/launcher/src/lamp/lamp_app.c
      :language: c
      :start-at: static const char *status_text
      :end-before: REINS_STATUS_ITEM_DEFINE

   Reins calls it on the :term:`UI thread`, so it must not block.
   The text has to stay the same until the next call.
   If you put it together yourself, use a static buffer, and only write to it in this function.

#. Register the item:

   .. literalinclude:: ../../../samples/reins/launcher/src/lamp/lamp_app.c
      :language: c
      :start-at: REINS_STATUS_ITEM_DEFINE
      :end-at: REINS_STATUS_ITEM_DEFINE

   The second parameter is the priority.
   Items with a higher number are more important: they are closer to the end of the bar, and disappear later if there is not enough space.
   The clock has 100, see :kconfig:option:`CONFIG_REINS_STATUS_CLOCK_PRIORITY`.

Tell when the text changes
**************************

Reins asks all items when a page opens.
In between, call :c:func:`reins_status_bar_refresh`:

.. literalinclude:: ../../../samples/reins/launcher/src/lamp/lamp_app.c
   :language: c
   :start-at: void lamp_switch
   :end-before: void lamp_change_brightness

You can call it from any thread and from an interrupt, for example in a service.
If the text depends on data of another thread, protect the data as usual.
Do not call it again and again without a reason, because each call wakes up the UI thread.

If the value comes from a ``zbus`` channel, you do not need this call.
Let the item :term:`watch` the channel, and read the channel in the function that returns the text:

.. literalinclude:: ../../../tests/subsys/reins/updates/src/status_bar.c
   :language: c
   :start-at: static const char *water_text
   :end-before: static const char *warning_text

.. literalinclude:: ../../../tests/subsys/reins/updates/src/status_bar.c
   :language: c
   :start-at: REINS_STATUS_ITEM_WATCH(water
   :end-at: REINS_STATUS_ITEM_WATCH(water

The first parameter is the name of the item, and the second one is the channel.
:c:func:`reins_status_bar_refresh_later` is important here.
If somebody else uses the channel at the moment, Reins asks the item again a few milliseconds later, and until then the item keeps its last text.

Test it
*******

In a :ref:`story <reins_test_workflow>`, the item has the id ``status-`` and its name:

.. literalinclude:: ../../../samples/reins/launcher/stories/apps.robot
   :language: robotframework
   :start-at: The status bar tells that the lamp is on
   :end-before: The status bar does not tell

Keep the text short.
On a display with 240 pixels, there is space for the clock and one more word if the title of the page is short.
:ref:`reins_status_bar_reference` describes what happens if there is not enough.
