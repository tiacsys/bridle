/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/**
 * @file
 * @brief What a page needs to draw with LVGL.
 */

#ifndef BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_H_
#define BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_H_

#include <lvgl.h>

#include <zephyr/sys/util.h>

#include <bridle/reins/asset.h>
#include <bridle/reins/icon.h>
#include <bridle/reins/page.h>
#include <bridle/reins/text.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief    Drawing pages with LVGL
 * @defgroup reins_backend_lvgl LVGL backend
 * @ingroup  reins_backend
 * @since    4.6
 * @version  0.1.0
 *
 * Only call these functions, and those of LVGL, on the UI thread. The callbacks
 * of a page and the event callbacks of LVGL always run there, and Reins or LVGL holds
 * lvgl_lock() meanwhile. Another thread that uses LVGL has to take this lock.
 * @{
 */

/**
 * @brief What a color is used for
 *
 * Use these instead of fixed colors, so that the page fits to every theme.
 *
 * A theme can leave out the optional roles. They then have the color of another role.
 */
enum reins_lvgl_color_role {
	/** Background of a page */
	REINS_LVGL_COLOR_BACKGROUND,
	/** Background of something that stands out from the page, such as a card */
	REINS_LVGL_COLOR_SURFACE,
	/** Text on the background or on a surface */
	REINS_LVGL_COLOR_TEXT,
	/** Less important text on the background or on a surface */
	REINS_LVGL_COLOR_TEXT_MUTED,
	/** Buttons, and everything else that the user should notice first */
	REINS_LVGL_COLOR_PRIMARY,
	/** Text on the primary color */
	REINS_LVGL_COLOR_ON_PRIMARY,
	/** Text and symbols for errors, on the background or on a surface */
	REINS_LVGL_COLOR_ERROR,
	/**
	 * Frame around the active widget, on the background or on a surface. Optional, the
	 * default is #REINS_LVGL_COLOR_TEXT.
	 */
	REINS_LVGL_COLOR_FOCUS,

	/** @cond INTERNAL_HIDDEN */
	REINS_LVGL_COLOR_COUNT,
	/** @endcond */
};

/** @brief What a text size is used for */
enum reins_lvgl_font_role {
	/** Additional information, such as a unit */
	REINS_LVGL_FONT_SMALL,
	/** Everything else, this is the default on a page */
	REINS_LVGL_FONT_NORMAL,
	/** The one thing that matters most on a page, such as a temperature */
	REINS_LVGL_FONT_LARGE,

	/** @cond INTERNAL_HIDDEN */
	REINS_LVGL_FONT_COUNT,
	/** @endcond */
};

/**
 * @brief What a space is used for
 *
 * All of these roles are optional.
 */
enum reins_lvgl_spacing_role {
	/** Between things that belong together. The default is half of the normal space. */
	REINS_LVGL_SPACING_SMALL,
	/**
	 * Between two widgets, and at the edge of a page. The default is 8 pixels. The frame
	 * around the active widget needs to fit in it.
	 */
	REINS_LVGL_SPACING_NORMAL,
	/** Inside of a widget, next to its text. The default is 1.5 times the normal space. */
	REINS_LVGL_SPACING_LARGE,

	/** @cond INTERNAL_HIDDEN */
	REINS_LVGL_SPACING_COUNT,
	/** @endcond */
};

/**
 * @brief Get the container of a page
 *
 * It is as large as the area for pages. Create all widgets in it. Reins deletes
 * it after `close`, together with everything in it.
 *
 * @param ctx The open page
 *
 * @return The container, never NULL
 */
lv_obj_t *reins_lvgl_container(const struct reins_page_context *ctx);

/**
 * @brief Get a color of the current theme
 *
 * @param role What the color is used for
 *
 * @return The color
 */
lv_color_t reins_lvgl_color(enum reins_lvgl_color_role role);

/**
 * @brief Get a font of the current theme
 *
 * @param role What the text size is used for
 *
 * @return The font, never NULL
 */
const lv_font_t *reins_lvgl_font(enum reins_lvgl_font_role role);

#if defined(CONFIG_REINS_LVGL_FONT_MONTSERRAT_DE) || defined(__DOXYGEN__)
/**
 * @name Montserrat with German letters
 *
 * With the characters and symbols of the fonts of LVGL, and the German letters, the euro
 * sign, German quotation marks and the dash, see @kconfig{CONFIG_REINS_LVGL_FONT_MONTSERRAT_DE}.
 * @{
 */
/** @brief Montserrat, 14 pixels */
extern const lv_font_t reins_lvgl_montserrat_14;
/** @brief Montserrat, 18 pixels */
extern const lv_font_t reins_lvgl_montserrat_18;
/** @brief Montserrat, 28 pixels */
extern const lv_font_t reins_lvgl_montserrat_28;
/** @} */
#endif

/**
 * @brief Get a space of the current theme
 *
 * @param role What the space is used for
 *
 * @return The space in pixels
 */
int32_t reins_lvgl_spacing(enum reins_lvgl_spacing_role role);

/**
 * @brief Is this much widget memory available in one piece?
 *
 * LVGL does not check all of its allocations, for example not the one for a style. So
 * something that has to work with little memory, such as a component, asks before it creates
 * its widgets. If the answer is false, there is also an error in the log.
 *
 * @param size Size in bytes
 *
 * @return true if there is enough memory
 */
bool reins_lvgl_has_memory(size_t size);

/**
 * @brief Show a text on a label, and keep it in the current language
 *
 * Use this instead of `lv_label_set_text(label, reins_text(&text))`. If the language changes
 * while the label exists, it shows the text in the new language. This needs no code in the
 * page. A second call on the same label replaces the text.
 *
 * Before you set another string on the label, call this function with NULL. Otherwise the
 * next change of the language overwrites your string.
 *
 * If a long text should end with dots, set the long mode of the label first. LVGL cannot write
 * dots into the constant string that the label gets otherwise.
 *
 * A text that the page formats, such as "%d min left", is not for this function. The page
 * watches the language with REINS_PAGE_WATCH_LANGUAGE() and formats it again.
 *
 * @param label A label
 * @param text  Text, or NULL to stop. The label keeps its string.
 */
void reins_lvgl_set_text(lv_obj_t *label, const struct reins_text *text);

/**
 * @brief Show an icon on an image widget
 *
 * A symbol always has the color that a text in its place would have, so it follows the states of
 * its row or button. An icon with its own colors does not change.
 *
 * @param image An image, from lv_image_create()
 * @param icon  Icon, see reins_icon
 * @param size  Size. If the build has only made the other one, the image shows that.
 */
void reins_lvgl_set_icon(lv_obj_t *image, const struct reins_icon *icon, enum reins_icon_size size);

/**
 * @brief Get the picture of an icon, for a widget or a style that takes an image of LVGL
 *
 * With reins_lvgl_set_icon(), a symbol also has the right color.
 *
 * @param icon Icon
 * @param size Size. If the build has only made the other one, this returns that.
 *
 * @return A `const lv_image_dsc_t *`, or NULL if the icon has no picture
 */
const void *reins_lvgl_icon(const struct reins_icon *icon, enum reins_icon_size size);

/**
 * @brief Show a picture behind the content of a page
 *
 * Call this in reins_page::open. The theme decides how much of the picture the user sees, so that
 * all texts are easy to read. A widget with a color of its own, such as a row of a list, covers
 * the picture.
 *
 * If there is no picture, the page has the plain background of the theme, and the log says why.
 *
 * @param ctx   The open page
 * @param asset Picture, one of reins_page::assets
 */
void reins_lvgl_set_background(const struct reins_page_context *ctx,
			       const struct reins_asset *asset);

/**
 * @brief Show a picture on an image widget
 *
 * The user sees it as it is, without the layer of a background. If there is no picture, the
 * image stays empty.
 *
 * @param ctx   The open page
 * @param image An image on this page, from lv_image_create()
 * @param asset Picture, one of reins_page::assets
 */
void reins_lvgl_set_asset(const struct reins_page_context *ctx, lv_obj_t *image,
			  const struct reins_asset *asset);

/**
 * @brief Give an element an id, so that tests can find it
 *
 * The id says what the element is for, such as "baking-time". It must be unique on
 * its page. The user does not see it. Without @kconfig{CONFIG_REINS_ELEMENT_IDS},
 * this function does nothing.
 *
 * @param obj Widget, or NULL if it could not be created
 * @param id  Id, only the pointer is stored
 */
static inline void reins_lvgl_set_id(lv_obj_t *obj, const char *id)
{
#ifdef CONFIG_REINS_ELEMENT_IDS
	if (obj != NULL) {
		lv_obj_set_name_static(obj, id);
	}
#else
	ARG_UNUSED(obj);
	ARG_UNUSED(id);
#endif
}

/** @} */

#ifdef __cplusplus
}
#endif

#endif /* BRIDLE_INCLUDE_BRIDLE_REINS_BACKENDS_LVGL_H_ */
