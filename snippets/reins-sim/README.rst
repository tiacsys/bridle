.. _snippet-reins-sim:

Simulated display for Reins (reins-sim)
#######################################

Overview
********

With this snippet, an application with :ref:`reins` runs on a PC.
The display is a window with 320 x 240 pixels in the color format RGB565, like that of many small displays.
The left mouse button is the finger on the touch panel.

It works in any project that uses |BRIDLE| as a module, and only with the boards ``native_sim`` (32-bit) and ``native_sim/native/64`` (64-bit).

Requirements
************

The window needs the development files of SDL2 and ``pkg-config`` on the PC:

.. tabs::

   .. group-tab:: Debian, Ubuntu

      .. code-block:: console

         $ sudo apt install libsdl2-dev pkg-config

   .. group-tab:: Fedora

      .. code-block:: console

         $ sudo dnf install sdl2-compat-devel pkgconf-pkg-config

   .. group-tab:: Nix

      The development shell of |BRIDLE| contains both.

This is enough for ``native_sim/native/64``.
The 32-bit ``native_sim`` needs the 32-bit version of SDL2, see :external+zephyr:ref:`nsim_per_disp_sdl`.

Programming
***********

Correct snippet designation must be entered when you invoke ``west build``.
For example:

   .. code-block:: console

      $ west build -b native_sim/native/64 -S reins-sim -t run <path to your application>

Another display size
********************

The settings of a snippet are applied after those of the application.
So this snippet wins over the :file:`app.overlay` and the :file:`prj.conf` of your application.
To use another size, write an overlay of its own, for example :file:`small.overlay`:

   .. code-block:: devicetree

      &sdl_dc {
              width = <240>;
              height = <240>;
      };

Add it on the command line, because these files come last:

   .. code-block:: console

      $ west build -b native_sim/native/64 -S reins-sim -t run <path to your application> \
           -- -DEXTRA_DTC_OVERLAY_FILE=small.overlay

:makevar:`EXTRA_CONF_FILE` does the same for Kconfig options.

Without a window
****************

On a computer without a screen, for example in CI, set ``SDL_VIDEODRIVER`` to ``dummy``:

   .. code-block:: console

      $ SDL_VIDEODRIVER=dummy west build -t run

If the application then stops with ``Failed to create SDL renderer``, SDL has no hardware renderer there.
Build it with :kconfig:option:`CONFIG_SDL_DISPLAY_USE_HARDWARE_ACCELERATOR` set to ``n``.

The application can still read the content of the display with :c:func:`display_read`.
