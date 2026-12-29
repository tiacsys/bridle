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

.. code-block:: c

   static int main_update(struct reins_page_context *ctx, const struct zbus_channel *channel)
   {
           struct main_page *page = ctx->state;
           struct heater_status status;
           int ret = zbus_chan_read(channel, &status, K_NO_WAIT);

           if (ret != 0) {
                   return ret;
           }
           lv_label_set_text_fmt(page->temperature, "%d °C", status.temperature);

           return 0;
   }

   REINS_PAGE_DEFINE(oven, main, &oven_title, struct main_page,
                     .open = main_open, .update = main_update);
   REINS_PAGE_WATCH(oven, main, heater_channel);

If a page watches several channels, compare ``channel`` with their addresses, for example ``channel == &heater_channel``.

Reins calls ``update`` on the :term:`UI thread`:

* once for each watched channel right after ``open``, before the page is visible, in no particular order
* after each change of a channel, as long as the page is open
* once for each channel if another page could not open and this one stays

Several changes can lead to a single call.
It is also possible that ``update`` is called although the value is still the same.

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
