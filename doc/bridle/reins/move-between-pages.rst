.. _reins_move_between_pages:

Move between pages
##################

Every thread can ask for another page.
The change happens a little later, on the :term:`UI thread`.

.. list-table::
   :header-rows: 1

   * - Function
     - Result
   * - :c:func:`reins_open`
     - opens a page and keeps the current one on the :term:`back stack`
   * - :c:func:`reins_replace`
     - opens a page instead of the current one, for example the next step of an assistant
   * - :c:func:`reins_back`
     - returns to the previous page, or to the default page of the app if the page was opened directly, see :ref:`reins_back_and_home`
   * - :c:func:`reins_home`
     - returns to the :term:`home page` and clears the back stack

Pass arguments to a page
************************

Arguments tell a page what it is about, for example which recipe to show:

.. code-block:: c

   struct recipe_args {
           int number;
   };

   struct recipe_args args = {.number = 7};

   reins_open("bake/recipe", &args, sizeof(args));

Reins copies them, so ``args`` can be a local variable.
The page finds the copy in its context:

.. code-block:: c

   static int recipe_open(struct reins_page_context *ctx)
   {
           const struct recipe_args *args = ctx->args;

           if (args == NULL || ctx->args_size != sizeof(*args)) {
                   return -EINVAL;
           }

           return show_recipe(ctx, args->number);
   }

``ctx->args`` is ``NULL`` if there are no arguments.
When the user comes back to the page, it gets the same arguments again.

Arguments can have up to :kconfig:option:`CONFIG_REINS_ARGS_SIZE` bytes.

:ref:`reins_apps_pages_state` explains what happens during a page change, and where to keep which data.
