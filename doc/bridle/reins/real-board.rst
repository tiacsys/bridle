.. _reins_real_board:

From the simulator to a real board
##################################

**The app stays the same, only the build command changes.**
In this lesson, you build the oven for a Raspberry Pi Pico with a small display.

.. admonition:: Prerequisites

   The app from :ref:`reins_live_data`, and the Zephyr SDK with the toolchain for Arm.

   To run the app, you also need a Raspberry Pi Pico and one of these displays:

   * :ref:`waveshare_pico_lcd_1_3`, 240 x 240 pixels, with a joystick and buttons
   * :ref:`waveshare_pico_restouch_lcd_2_8`, 240 x 320 pixels, with a touch panel

.. warning::

   Nobody has tried this lesson on real hardware yet.
   The app builds for both displays, and the simulator shows it in both sizes.
   What happens on the board is an expectation: the steps from `Copy it to the board`_ on are not tested.

Try the size of the display first
*********************************

The simulated display has 320 x 240 pixels, but the new one is narrower.
Create the file :file:`small.overlay` in the folder :file:`bake`:

.. code-block:: devicetree

   &sdl_dc {
           width = <240>;
           height = <240>;
   };

Build the app with it:

.. code-block:: console

   $ west build -p -b native_sim/native/64 -S reins-sim -t run bake -- \
          -DEXTRA_DTC_OVERLAY_FILE=small.overlay

Everything still fits, because the app aligns its widgets to the edges of the page.
For the display with touch panel, use a height of 320.

Build it for the board
**********************

For Zephyr, the display is a :external+zephyr:ref:`shield <shields>`, so name the board and the shield:

.. tabs::

   .. group-tab:: Pico LCD 1.3

      .. code-block:: console

         $ west build -p -b rpi_pico/rp2040/bbe --shield waveshare_pico_lcd_1_3 -S usb-console bake

   .. group-tab:: Pico ResTouch LCD 2.8

      .. code-block:: console

         $ west build -p -b rpi_pico/rp2040/bbe --shield waveshare_pico_restouch_lcd_2_8 -S usb-console bake

``-p`` starts with an empty build folder, because the last build was for another board.
The snippet :ref:`snippet-usb-console` sends the log over the USB cable.

You did not have to change the app.
It never mentions the size of the display, its driver, or a key: the shield knows all that.

At the end, the linker tells how much memory the firmware needs.
This is for the display with 1.3 inch:

.. code-block:: none

   Memory region         Used Size  Region Size  %age Used
         BOOT_FLASH:         256 B        256 B    100.00%
              FLASH:      390952 B    2096896 B     18.64%
                RAM:       77368 B       264 KB     28.62%

Copy it to the board
********************

#. Hold the button :kbd:`BOOTSEL` of the Pico while you connect it to the PC.
   It appears as a USB drive.

#. Copy the firmware to it:

   .. code-block:: console

      $ west flash -r uf2

The board restarts by itself, and the display should show the temperature of the oven.

Operate it
**********

.. tabs::

   .. group-tab:: Pico LCD 1.3

      The joystick moves the :term:`focus`, and pressing it selects a button.
      :guilabel:`B` goes back, and :guilabel:`A` leads to the :term:`home page`.
      The shield defines this, see :ref:`reins_map_buttons` to change it.

   .. group-tab:: Pico ResTouch LCD 2.8

      Touch the buttons.
      Touch the house in the :term:`status bar` to return to the home page.

The Pico appears on the PC as a serial port, for example :file:`/dev/ttyACM0`.
Open it with a terminal program to see the log.

If the display stays dark
*************************

* Look at the log for errors, :ref:`reins_configuration_errors` explains those of Reins.
* Try the display without Reins, with the samples in the description of the shield.

Another display
***************

Reins works with every display that Zephyr and LVGL support.
A shield or board that nobody has prepared for Reins may need two things:

* a touch panel needs a node ``zephyr,lvgl-pointer-input`` in the devicetree
* keys need a node ``bridle,reins-actions``, see :ref:`reins_map_buttons`

Next
****

You have reached the end of the lessons.
From here, you can go on with:

* :ref:`reins_reduce_memory`, if the firmware does not fit or if you need the memory for something else
* the sample :ref:`reins-oven-sample`, which has a second app with a curve of the temperature
* :ref:`reins_presentation_only`, to understand why the heater is not a part of the app
* :ref:`reins_data_updates`, for the exact rules of ``update``
* :ref:`reins_apps_pages_state`, to learn more about page changes and where to keep which data
