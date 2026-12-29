/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <string.h>

#include <zephyr/ztest.h>

#include <bridle/reins/reins.h>

/**
 * @defgroup bridle_reins_registry_tests Reins Registry Tests
 * @ingroup  all_tests
 * @since    4.6
 * @version  1.0.0
 */

struct kitchen_state {
	int target;
};

struct kitchen_main_state {
	char text[10];
};

REINS_TEXT_DEFINE(kitchen_title, "Kitchen", "name of the app");
REINS_TEXT_DEFINE(attic_title, "Attic");

static int open_page(struct reins_page_context *ctx)
{
	ARG_UNUSED(ctx);

	return 0;
}

/* Two apps with the same order, defined in the opposite order of their names. */
REINS_APP_DEFINE(kitchen, &kitchen_title, "main", struct kitchen_state, .order = 50);
REINS_APP_DEFINE(attic, &attic_title, "only", struct reins_no_state, .order = 50, .hidden = true);

REINS_PAGE_DEFINE(kitchen, zoom, &kitchen_title, struct reins_no_state, .open = open_page,
		  .order = 1);
REINS_PAGE_DEFINE(kitchen, main, &kitchen_title, struct kitchen_main_state, .open = open_page,
		  .order = 2);
REINS_PAGE_DEFINE(kitchen, help, &kitchen_title, struct reins_no_state, .open = open_page,
		  .order = 2);
REINS_PAGE_DEFINE(attic, only, &attic_title, struct reins_no_state, .open = open_page);

/* A page for the app of another module. */
REINS_PAGE_DEFINE(garage, light, &attic_title, struct reins_no_state, .open = open_page);

/**
 * @brief Apps are listed by order and then by name, including those of other modules
 *
 * @ingroup bridle_reins_registry_tests
 */
ZTEST(reins_registry, test_list_apps)
{
	const struct reins_app *app = reins_app_next(NULL);

	zassert_not_null(app);
	zassert_str_equal(app->name, "garage");
	zassert_equal(app->order, CONFIG_GARAGE_ORDER);

	app = reins_app_next(app);
	zassert_not_null(app);
	zassert_str_equal(app->name, "attic");
	zassert_true(app->hidden);

	app = reins_app_next(app);
	zassert_not_null(app);
	zassert_str_equal(app->name, "kitchen");
	zassert_false(app->hidden);

	zassert_is_null(reins_app_next(app));
}

/**
 * @brief Pages of one app are listed by order and then by name
 *
 * @ingroup bridle_reins_registry_tests
 */
ZTEST(reins_registry, test_list_pages)
{
	static const char *const expected[] = {"zoom", "help", "main"};
	const struct reins_app *kitchen = reins_page_find("kitchen")->app;
	const struct reins_page *page = NULL;

	ARRAY_FOR_EACH(expected, i) {
		page = reins_page_next(kitchen, page);
		zassert_not_null(page);
		zassert_str_equal(page->name, expected[i]);
	}

	zassert_is_null(reins_page_next(kitchen, page));
}

/**
 * @brief Pages are found by their full name, or by the name of the app
 *
 * @ingroup bridle_reins_registry_tests
 */
ZTEST(reins_registry, test_find)
{
	const struct reins_page *page = reins_page_find("kitchen/main");

	zassert_not_null(page);
	zassert_str_equal(page->app->name, "kitchen");
	zassert_str_equal(page->name, "main");
	zassert_equal(page->state_size, sizeof(struct kitchen_main_state));
	zassert_equal_ptr(reins_page_find("kitchen"), page);

	zassert_not_null(reins_page_find("garage/door"));
	zassert_not_null(reins_page_find("garage/light"));
}

/**
 * @brief Names that do not exist are not found, even if they are similar
 *
 * @ingroup bridle_reins_registry_tests
 */
ZTEST(reins_registry, test_find_missing)
{
	static const char *const missing[] = {
		"",         "/",          "/main",         "cellar",       "cellar/main",
		"kitchen/", "kitche",     "kitchens",      "kitchen/mai",  "kitchen/mains",
		"Kitchen",  "attic/main", "kitchen/main/", "kitchen/door",
	};

	ARRAY_FOR_EACH(missing, i) {
		zassert_is_null(reins_page_find(missing[i]), "found '%s'", missing[i]);
	}

	zassert_is_null(reins_page_find(NULL));
}

/**
 * @brief The app state is zeroed at boot
 *
 * @ingroup bridle_reins_registry_tests
 */
ZTEST(reins_registry, test_app_state)
{
	const struct kitchen_state *state = reins_page_find("kitchen")->app->state;

	zassert_not_null(state);
	zassert_equal(state->target, 0);
}

/**
 * @brief Texts are English, as long as there are no translations
 *
 * @ingroup bridle_reins_registry_tests
 */
ZTEST(reins_registry, test_text)
{
	zassert_str_equal(kitchen_title.id, "kitchen_title");
	zassert_str_equal(reins_text(&kitchen_title), "Kitchen");
	zassert_str_equal(reins_text(reins_page_find("garage")->title), "Garage");
}

ZTEST_SUITE(reins_registry, NULL, NULL, NULL, NULL, NULL);
