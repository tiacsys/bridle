.. _reins_glossary:

Glossary of Reins
#################

These terms have a fixed meaning in Reins.

.. glossary::

   app
      A part of the product with a name and a title of its own, made of one or more pages.
      An app only presents data.
      Work that has to go on in the background belongs into a service outside the app.

   app state
      Memory of an app that all its pages share.
      It exists all the time and survives page changes.

   default page
      The page that opens when only the app is named, for example ``bake`` instead of ``bake/main``.

   home page
      The page that opens at startup, selected with :kconfig:option:`CONFIG_REINS_HOME`.

   page
      What the display shows at one time.
      A page belongs to an app, and its full name contains both, for example ``bake/main``.

   page state
      Memory of a page.
      It is zeroed when the page opens and is gone when it closes.

   startup handler
      A function of the product that runs before the home page opens.
