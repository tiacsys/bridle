.. _reins_glossary:

Glossary of Reins
#################

These terms have a fixed meaning in Reins.

.. glossary::

   action
      What the user wants to do, for example go back, independent of the input device.
      The devicetree maps input devices to actions.

   app
      A part of the product with a name and a title of its own, made of one or more pages.
      An app only presents data.
      Work that has to go on in the background belongs into a service outside the app.

   app state
      Memory of an app that all its pages share.
      It exists all the time and survives page changes.

   back stack
      The pages to which the user can go back.
      It contains only names and arguments, the pages themselves are closed.
      The :term:`home page` is not in it, so it is empty if the current page is on top of the home page.

   backend
      The connection between Reins and a graphics library.
      Every image has exactly one, selected in Kconfig.

   component
      A ready-made part of a page, for example a list.
      The components of Reins are in a library with the name Buckles.

   container
      The part of the display that belongs to a page.
      Reins creates it before the page opens and deletes it with all its content after the page has closed.

   default page
      The page that opens when only the app is named, for example ``bake`` instead of ``bake/main``.

   dialog
      A short text on top of the page that waits for an answer.
      A dialog of a page belongs to this page and closes with it.
      A :term:`system dialog` does not belong to any page.

   focus
      Marks the element that the next :term:`action` applies to.
      It is hidden while the user touches the display, and the :term:`theme` decides what it looks like.

   home page
      The page that opens at startup, selected with :kconfig:option:`CONFIG_REINS_HOME`.

   launcher
      An app that lists all other apps, so that the user can open them.
      It comes with Reins, and is the :term:`home page` unless the product selects another one.

   layout
      Divides a page into its parts, for example a list or free space with buttons below it.
      It adds a button that leads back if the device needs one.

   page
      What the display shows at one time.
      A page belongs to an app, and its full name contains both, for example ``bake/main``.

   page state
      Memory of a page.
      It is zeroed when the page opens and is gone when it closes.

   role
      What a color, a text size or a space is used for, for example the background or an error.
      Pages use roles, and the :term:`theme` decides what they look like.
      All of them are in :ref:`reins_theme_roles`.

   service
      A part of the product that does the actual work, for example controls a heater.
      It does not know anything about Reins, and goes on whatever page is open.

   setting
      A value that the user selects and that Reins keeps, for example the language.
      See :ref:`reins_settings_reference`.

   startup handler
      A function of the product that runs before the home page opens.

   status bar
      The line at the top of the display, with the title of the page, a way home, and items such as the clock.
      It is part of the :term:`System UI`.

   System UI
      What Reins itself shows around or above a page.
      An app only says what to show there, and Reins decides what it looks like.
      These are the :term:`status bar` and the :term:`dialogs <dialog>`.
      The :term:`launcher` is not part of it, because it is an ordinary app.

   system dialog
      A :term:`dialog` that is visible on any page, for example an alarm.
      Any thread can open it, and it is part of the :term:`System UI`.

   theme
      The look of all pages: the colors, the fonts and the spaces for the :term:`roles <role>`, and the styles of the widgets.
      This includes how the user sees which widget is active.
      Every image has exactly one theme.
      |BRIDLE| comes with Chestnut, a dark theme, and a product can bring its own.

   transition
      What the user sees between two pages, for example how the new page slides over the old one.

   update
      Reins tells a page that a value has changed, by calling its ``update`` on the :term:`UI thread`.
      The page reads the latest value itself.

   UI thread
      The only thread that runs the callbacks of pages.
      The backend provides it.

   watch
      A page or an item of the :term:`status bar` can watch a ``zbus`` channel, on which a :term:`service` publishes its values.
      Reins then shows each change, a page does this in its :term:`update`.
