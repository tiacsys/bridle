.. _telemetry_live_view:

Live view in the browser
########################

A device can send its telemetry to a browser. The page shows the curves of all
channels on one time axis, and a vertical line for each event. It needs no
program on the PC and no internet.

.. warning::

   There is no login and no encryption. Everybody who can connect to the port of
   the device can read the data. Do not use this service in an open network.

   This is also true for each web page that is open in a browser on a PC that can
   connect to the device, even if the server only accepts connections from this
   PC. Such a page can read the values and take the only place.

Try it on the PC
****************

The sample :ref:`telemetry-sample` works on |zephyr:board:native_sim|. The
network needs no setup, because the firmware uses the sockets of the PC. Only
programs on the same PC can connect, and this includes the pages in its browser.

#. Build and run the sample with the WebSocket:

   .. zephyr-app-commands::
      :app: bridle/samples/telemetry
      :build-dir: telemetry-native_sim
      :board: native_sim/native/64
      :west-args: -p
      :gen-args: -DEXTRA_CONF_FILE=websocket.conf
      :goals: run
      :host-os: unix

#. Open http://localhost:8080 in a browser.

If another program uses the port, the console shows an error of ``bind``. Then the
server tries again each second. To use another port, change
:kconfig:option:`CONFIG_TELEMETRY_WEBSOCKET_PORT`.

.. figure:: images/live-view.png
   :alt: The page with three plots, events and states

   The live view of the sample

What the page shows
*******************

* Each group of channels has a plot. If the channels have different units, there
  is a plot for each unit.
* An interruption of a curve is a time without samples.
* A red area shows lost data, because the device had no free buffer. The header
  of the page shows the number of lost samples and events.
* A gray area shows a time without a connection. The page connects again without
  your help. After a network failure this can take some time, because the device
  still has the lost connection. After a restart of the device, the page starts
  again with empty plots.
* The labels above the plots are the events. If there are many, a label is shorter
  or missing. The list on the right has all of them.
* An event that is more than 100 ms older than the connection counts as a state. A
  device that reports an event so late can thus lose it from the list, but only if
  the page connects at this moment.
* The legend shows the newest value, or the value at the mouse pointer.

To look at a part of the time, draw over it with the mouse. The button
:guilabel:`Follow` returns to the newest data.

All times are the time since the start of the device.

Add it to an application
************************

#. Switch on the network of your board, with TCP and IPv4 or IPv6.
#. Enable :kconfig:option:`CONFIG_TELEMETRY` and
   :kconfig:option:`CONFIG_TELEMETRY_WEBSOCKET`.
#. Set :kconfig:option:`CONFIG_MAIN_STACK_SIZE` to 3072 or more. The network
   calculates a hash when it starts.

The service starts the HTTP server of Zephyr at the port
:kconfig:option:`CONFIG_TELEMETRY_WEBSOCKET_PORT`. The path of the WebSocket is
``/telemetry``.

The page needs approximately 54 KB of flash. If your device has less, disable
:kconfig:option:`CONFIG_TELEMETRY_WEBSOCKET_PAGE`. Then open the page as a file on
the PC:

.. code-block:: console

   $ python3 bridle/scripts/telemetry/bundle_page.py telemetry.html

Open the file :file:`telemetry.html` in a browser. Type the address and the port
of the device, and click :guilabel:`Connect`.

One reader at a time
********************

The device sends its data to one reader. A second page shows the message *The
device already has another reader.* Close the first page, and then click
:guilabel:`Connect` in the second one.

A browser that hangs or that disappears does not delay the device. The
device closes the connection in these cases:

* The reader does not accept a message in the time of
  :kconfig:option:`CONFIG_TELEMETRY_WEBSOCKET_SEND_TIMEOUT_MS`.
* The reader does not answer. The device asks after each
  :kconfig:option:`CONFIG_TELEMETRY_WEBSOCKET_ALIVE_MS`, and it waits for three of
  these times. Keep this option below 20 s: after a network failure, the page waits
  only 60 s for its place.

Then the next reader can connect.

A new reader waits up to 0.5 s for the end of the one before. During this time, the
HTTP server of Zephyr answers no other request, because it has only one thread.
This matters if your application has web pages of its own.

Effect on other threads
***********************

A thread of its own sends the messages. Its priority is
:kconfig:option:`CONFIG_TELEMETRY_WEBSOCKET_THREAD_PRIORITY`. The default is 13, one
step above the thread of the :ref:`script`. Thus the live view continues while a
script calculates.

The price is some time for each message, but only while a reader is connected. A
script that reports events all the time becomes slower. If the script is more
important than the live view, set the priority to 14. Then a script that does not
wait can delay the messages. If the buffers are full, data is lost, and the page
shows it.

.. _telemetry_recording:

Record a run
************

The page records all data from the moment it connects. The header shows the size
of the recording.

* :guilabel:`Save recording` saves it as a file. The file contains all messages of
  the telemetry, one after the other and unchanged.
* :guilabel:`Open recording` shows such a file, also without a device. If the file
  is damaged, the page shows the data before the damaged place.

Under :guilabel:`Run` you choose what the page shows: all data, or one run of a
:ref:`script <script>`. A run of a script lasts until the next one starts. A mark
shows if a script is running or was aborted, or if a run is *not complete*: the
page connected after its start, lost events or the connection, or did not get its
end. After a restart of the device, its time starts again. The recording then has a
part for each start.

The recording is only in the memory of the browser, so save it before you leave the
page. The page asks before another recording replaces data that is not saved. If you
close or reload the page, it can only ask if you clicked into it before: this is a
rule of the browser. At 128 MB the page closes the connection and tells you to save
the recording. If you connect again, a new recording starts.

.. note::

   A file does not contain the time of the PC. If the device restarts, and it runs
   longer than before when the page connects again, an opened file shows both
   starts as one.

Export to a spreadsheet
***********************

:guilabel:`Save as CSV` saves the chosen run as a table. There is one line for each
time. The first two columns are the time of the device and the time from the start of
the run. Then there is one column for each channel. The last two columns contain the
events, and the data that was lost. The groups have different rates, so many cells are
empty. In a chart, choose the type *XY (Scatter)*, and let it ignore or connect empty
cells.

The numbers have up to 15 digits, without rounding errors of the page. A value that is infinite or not a number (NaN)
is an empty cell. The page asks before it makes a file with more lines than a usual
spreadsheet can open.

If your spreadsheet uses a decimal comma, select :guilabel:`Decimal comma`. Then a
semicolon separates the cells. The page selects it for you if the language of the
browser uses a decimal comma.

.. _telemetry_check_page:

Check the page
**************

If you change the page, run this script. It needs Firefox on the PC. It opens a
recording with known contents, and compares the values, the gaps and the lines
that the page shows:

.. code-block:: console

   $ python3 bridle/scripts/telemetry/check_page.py

A second script does the same for recordings and the CSV file:

.. code-block:: console

   $ python3 bridle/scripts/telemetry/check_recording.py

With the address of a device, the first script watches the live view for some time. It
fails if data is lost, or if the delay increases:

.. code-block:: console

   $ python3 bridle/scripts/telemetry/check_page.py --device localhost:8080 --time 600

The figure on this page comes from the same script, with the option
``--screenshot``.
