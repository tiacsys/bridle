.. _reins_change_the_look:

Change the look of a product
############################

The :term:`theme` decides what all pages look like.
|BRIDLE| comes with Chestnut, a dark theme with the font Montserrat in three sizes.
A product can use other fonts in Chestnut, or a theme of its own.
The pages do not change, because they only use :term:`roles <role>`.

Use other fonts in Chestnut
***************************

#. Disable the fonts of Chestnut in the :file:`prj.conf` of the product, and enable the fonts of LVGL that you need instead:

   .. code-block:: cfg

      CONFIG_REINS_LVGL_THEME_CHESTNUT_MONTSERRAT=n
      CONFIG_LV_FONT_MONTSERRAT_16=y

#. Define one font for each role in a source file of the product:

   .. code-block:: c

      #include <bridle/reins/backends/lvgl_theme.h>

      LV_FONT_DECLARE(my_font_12);
      LV_FONT_DECLARE(my_font_40);

      const lv_font_t *const reins_lvgl_chestnut_fonts[REINS_LVGL_FONT_COUNT] = {
              [REINS_LVGL_FONT_SMALL] = &my_font_12,
              [REINS_LVGL_FONT_NORMAL] = &lv_font_montserrat_16,
              [REINS_LVGL_FONT_LARGE] = &my_font_40,
      };

The font converter of LVGL makes ``my_font_12`` and ``my_font_40`` from a font file.

Fonts that no role uses do not get into the image.
The normal font is also the default font of LVGL, so there is no additional one for it.

.. _reins_select_transition:

Select how pages change
***********************

By default, pages slide in the simulator and change at once on a real device.
A :term:`transition` draws the whole display several times, and not every display is fast enough for that.

.. figure:: img/page-slide.webp
   :alt: A page moves in from the right over the list of the gallery, and out again

   The transition slide

#. Select the transition in the :file:`prj.conf` of the product:

   .. code-block:: cfg

      CONFIG_REINS_TRANSITION_SLIDE=y

   To change pages at once, also in the simulator, use :kconfig:option:`CONFIG_REINS_TRANSITION_NONE` instead.

#. If 200 ms are too short or too long, set the duration in milliseconds:

   .. code-block:: cfg

      CONFIG_REINS_TRANSITION_DURATION=300

#. Look at the transition on the real device.
   If it is not smooth, use a longer duration, or no transition.

#. Check the widget memory, see :ref:`reins_reduce_memory`.
   A transition needs both pages and a reserve of 2.5 KB.
   If there is less, the page changes at once.

The product selects one transition for all pages.
A page or an app cannot select its own.

.. _reins_dialog_effects:

Give dialogs more depth
***********************

By default, a :term:`dialog` is a plain box.
Chestnut has three effects for dialogs, each with its own option:

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Option
     - Effect
   * - :kconfig:option:`CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_SHADOW`
     - The box has a soft shadow.
       On a dark page, the user does not see much of it.
   * - :kconfig:option:`CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_TRANSLUCENT`
     - A part of the page shines through the box, but all texts keep the necessary contrast.
   * - :kconfig:option:`CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_BLUR`
     - The page behind the dialog is blurred.

.. figure:: img/dialog-plain.webp
   :alt: A dialog opens as a plain box above a page that is a bit darker

   A dialog without effects

.. figure:: img/dialog-effects.webp
   :alt: A dialog opens, the page around it is blurred, and very little of the page shines through the box

   The same dialog with all three effects

The gallery shows all effects, see :ref:`reins-gallery-sample`.

#. Enable the effects in the :file:`prj.conf` of the product:

   .. code-block:: cfg

      CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_SHADOW=y
      CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_TRANSLUCENT=y

#. If you want the blur, also set a draw buffer for the whole display:

   .. code-block:: cfg

      CONFIG_REINS_LVGL_THEME_CHESTNUT_DIALOG_BLUR=y
      CONFIG_LV_Z_VDB_SIZE=100

   With a smaller buffer, LVGL blurs each strip of the display alone, and the user sees the edges of the strips.
   The option is then not available: the build shows a warning, and the page is not blurred.

#. Open a dialog over the page with the most text.
   If the text of the page disturbs the reader, add the blur or disable the translucent box.
   With 16 bit colors, a translucent box looks slightly more olive than a plain one, because LVGL rounds down when it mixes colors.

#. Measure the time to draw on the real device.
   With each effect, LVGL has to mix colors.
   With the blur, each change on the display draws the whole page again while a dialog is open.

The pages and the calls that open a dialog do not change.
If there is not enough widget memory for the effects when a dialog opens, the dialog is plain, and the log contains a warning.

This is what each effect adds to the :ref:`oven sample <reins-oven-sample>` on a Raspberry Pi Pico with the :ref:`waveshare_pico_lcd_1_3`:

.. list-table:: Additional memory for each effect, in bytes
   :header-rows: 1

   * - Effect
     - Flash
     - RAM
   * - Shadow
     - 516
     - 0
   * - Translucent box
     - 420
     - 0
   * - Blur
     - 468
     - 103680

The RAM of the blur is the larger draw buffer, 115200 bytes instead of 11520.
LVGL needs 1.6 KB of the :ref:`widget memory <reins_reduce_memory>` each time that it draws the shadow.
Keep this reserve as long as a dialog is open, not only when it opens, because the page behind it can also use widget memory.
Each effect was measured alone.
The effects share some code, so all of them together need less flash than the sum.

An image without effects has the same size as before.

.. note::

   The sizes come from the build.
   The effects were only tested in the simulator, not on a board, and nobody has measured the time to draw.

.. _reins_motion:

Move long texts and bars
************************

By default, a text that is too long ends with dots, and a bar jumps to a new value.
Chestnut can move both:

.. list-table::
   :header-rows: 1
   :widths: 45 55

   * - Option
     - Effect
   * - :kconfig:option:`CONFIG_REINS_LVGL_THEME_CHESTNUT_TEXT_ROLL`
     - While an element has the :term:`focus`, a text in it that is too long moves to its end and back.
       All other long texts end with dots.
       If the user works with touch, no focus is visible.
       Then the long texts of all elements move once when the page opens.
   * - :kconfig:option:`CONFIG_REINS_LVGL_THEME_CHESTNUT_BAR_GLIDE`
     - A bar moves to its new value.
       If another value comes during that time, the bar goes on from where it is.

.. figure:: img/rolling-text.webp
   :alt: The focus moves to a row, and its long title moves to its end

   The title of the row with the focus moves

.. figure:: img/gliding-bar.webp
   :alt: A bar moves to a higher value and back when the user selects the buttons

   A bar moves to its new value

The gallery shows all effects, see :ref:`reins-gallery-sample`.

#. Enable what you need in the :file:`prj.conf` of the product:

   .. code-block:: cfg

      CONFIG_REINS_LVGL_THEME_CHESTNUT_TEXT_ROLL=y
      CONFIG_REINS_LVGL_THEME_CHESTNUT_BAR_GLIDE=y

#. If a bar is too fast or too slow, set the duration in milliseconds:

   .. code-block:: cfg

      CONFIG_REINS_LVGL_BAR_GLIDE_DURATION=300

#. If a text with the focus should move more or less often than three times, set the number of rounds.
   With ``0``, it never stops:

   .. code-block:: cfg

      CONFIG_REINS_LVGL_TEXT_ROLL_ROUNDS=5

#. Look at the motion on the real device.
   If it is not smooth, disable it.

The pages do not change.
A page sets the value of a bar with ``LV_ANIM_OFF``, as before.

Motion never blocks the input.
With keys, the display draws the element with the focus again and again while its text moves, and this costs energy.
So the text stops after some rounds, and moves again when its element gets the focus the next time.
Nothing moves during a :term:`transition` or behind a :term:`dialog`.
If the dialog blurs the page, the texts in the dialog do not move either, because each step would draw the whole page again.

These parts do not move:

- a text that does not belong to an element, for example a heading
- the text of an element that is disabled
- a text with more than one line
- the title in the status bar
- the first value of a bar when its page opens, and the first value after a new range
- a slider, because it follows the finger

If there is not enough widget memory to move a text, the text ends with dots.

The :ref:`shell commands <reins_shell_commands>` report the whole text, also if the user sees dots.
They wait until a bar has reached its value, but not longer than one glide takes, and they do not wait for a text.

Measured in the same way as the :ref:`effects of dialogs <reins_dialog_effects>`:

.. list-table:: Additional memory for motion, in bytes
   :header-rows: 1

   * - Option
     - Flash
     - RAM
   * - Long texts
     - 1200
     - 0
   * - Bars
     - 460
     - 0

Each bar also needs a few bytes of widget memory.
An image without these options has the same size as before.

Use your own theme
******************

If other fonts are not enough, the product brings its own colors, spaces and styles, see :ref:`reins_write_theme`.
