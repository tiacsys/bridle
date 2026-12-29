.. _reins_data_updates:

Data updates
############

A page or an item of the :term:`status bar` can watch ``zbus`` channels.
Reins then tells it when there is a new value.
:ref:`reins_presentation_only` explains the idea behind it.

This needs :kconfig:option:`CONFIG_REINS_WATCH`, which is enabled by default if the product uses :kconfig:option:`CONFIG_ZBUS`.

Pages
*****

:c:macro:`REINS_PAGE_WATCH` names a channel, and ``update`` shows its value.
Use the macro once for each channel:

.. literalinclude:: ../../../samples/reins/oven/src/pages/main.c
   :language: c
   :start-at: static int main_update
   :end-before: /* The heater answers

.. literalinclude:: ../../../samples/reins/oven/src/pages/main.c
   :language: c
   :start-at: REINS_PAGE_DEFINE(oven, main
   :end-before: REINS_PAGE_DEFINE(oven, timer

This is from the :ref:`oven sample <reins-oven-sample>`.
The tutorial :ref:`reins_live_data` shows it step by step.

If a page watches several channels, compare ``channel`` with their addresses, for example ``channel == &heater_channel``.

Reins calls ``update`` on the :term:`UI thread`:

* once for each watched channel right after ``open``, before the page is visible, in no particular order
* after each change of a channel, as long as the page is open
* once for each channel if another page could not open and this one stays

Several changes can lead to a single call.
It is also possible that ``update`` is called although the value is still the same.
If the page needs to know how much time has passed, for example for a curve, put the time into the message.
The Monitor app of the :ref:`oven sample <reins-oven-sample>` does this.

.. list-table::
   :header-rows: 1

   * - Return value
     - Effect
   * - 0
     - none
   * - ``-EBUSY`` or ``-EAGAIN``, from ``zbus_chan_read()``
     - Somebody else uses the channel at the moment.
       Reins calls ``update`` again after a few milliseconds.
   * - any other error
     - Reins logs it, but only once until the page closes.

.. important::

   Always return the error of ``zbus_chan_read()``.
   Otherwise the page can miss the last value.

A page opens even if a channel is busy, and then gets the value a little later.
So create the labels in ``open`` with a text such as ``--``.

If there is no value yet
************************

If nobody has published a value yet, ``zbus_chan_read()`` returns the initial value, the last parameter of ``ZBUS_CHAN_DEFINE()``.
Reins cannot tell the difference.
If the page has to know it, select an initial value that is not possible otherwise, or add a member such as ``valid`` to the message.

Items of the status bar
***********************

:c:macro:`REINS_STATUS_ITEM_WATCH` lets Reins ask the items for their text after each change.
There is no ``update``, because the item reads the channel in the function that returns its text, see :ref:`reins_add_status_item`.

Senders
*******

A service publishes as usual, from a thread or from an interrupt, and does not wait for the UI thread to draw.

While a page reads a value, the channel is locked for as long as copying the message takes.
If a sender comes at exactly this moment, ``zbus_chan_pub()`` waits for up to its timeout.
With ``K_NO_WAIT``, and always in an interrupt, it returns ``-EBUSY`` instead, and the value is not published.
So give the sender a short timeout, and in an interrupt, publish the value again later.

A page must not keep a channel locked with ``zbus_chan_claim()`` while it draws, because this stops the sender.

Names of channels
*****************

The name of a watched channel must not be the beginning of the name of another channel, such as ``temp`` and ``temperature``.
In this case ``zbus`` may no longer call the observers from ``ZBUS_CHAN_DEFINE()``.
Reins checks this at startup, see :ref:`reins_configuration_errors`.
With a common ending, such as ``temp_channel`` and ``temperature_channel``, this cannot happen.
