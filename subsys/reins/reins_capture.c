/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* Screenshots in the simulator, read back from the display */

#include <errno.h>
#include <stdio.h>

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/drivers/display.h>
#include <zephyr/sys/util.h>

#include "reins_capture_bottom.h"
#include "reins_internal.h"

#define DISPLAY DT_CHOSEN(zephyr_display)
#define WIDTH   DT_PROP(DISPLAY, width)

/* Extend a color of 5 or 6 bits to 8 bits, so that white stays white. */
static uint8_t extend(uint16_t value, unsigned int bits)
{
	return (value << (8 - bits)) | (value >> (2 * bits - 8));
}

static int write_rows(const struct device *display, void *file, uint16_t height)
{
	static uint16_t pixels[WIDTH];
	static uint8_t row[3 * WIDTH];
	const struct display_buffer_descriptor desc = {
		.buf_size = sizeof(pixels),
		.width = WIDTH,
		.height = 1,
		.pitch = WIDTH,
	};

	for (uint16_t y = 0; y < height; y++) {
		int ret = display_read(display, 0, y, &desc, pixels);

		if (ret != 0) {
			return ret;
		}
		for (size_t x = 0; x < WIDTH; x++) {
			row[3 * x] = extend(pixels[x] >> 11, 5);
			row[3 * x + 1] = extend((pixels[x] >> 5) & BIT_MASK(6), 6);
			row[3 * x + 2] = extend(pixels[x] & BIT_MASK(5), 5);
		}
		if (reins_capture_write_bottom(file, row, sizeof(row)) != 0) {
			return -EIO;
		}
	}

	return 0;
}

int reins_capture(const char *path)
{
	const struct device *display = DEVICE_DT_GET(DISPLAY);
	struct display_capabilities capabilities;
	char header[32];
	void *file;
	int length;
	int ret;

	display_get_capabilities(display, &capabilities);
	if (capabilities.current_pixel_format != PIXEL_FORMAT_RGB_565 ||
	    capabilities.x_resolution != WIDTH) {
		return -ENOTSUP;
	}

	file = reins_capture_open_bottom(path);
	if (file == NULL) {
		return -EIO;
	}

	length = snprintf(header, sizeof(header), "P6\n%d %d\n255\n", WIDTH,
			  capabilities.y_resolution);
	ret = reins_capture_write_bottom(file, header, length) == 0
		      ? write_rows(display, file, capabilities.y_resolution)
		      : -EIO;

	/* The last part reaches the disk here, so this can fail, too. */
	if (reins_capture_close_bottom(file) != 0 && ret == 0) {
		ret = -EIO;
	}

	return ret;
}
