/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

/* An entropy driver that does not work, like one that needs Bluetooth before bt_enable() */

#include <errno.h>

#include <zephyr/drivers/entropy.h>

#define DT_DRV_COMPAT vnd_failing_entropy

static int get_entropy(const struct device *device, uint8_t *buffer, uint16_t length)
{
	ARG_UNUSED(device);
	ARG_UNUSED(buffer);
	ARG_UNUSED(length);

	return -ENOTSUP;
}

static DEVICE_API(entropy, driver_api) = {
	.get_entropy = get_entropy,
};

DEVICE_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, PRE_KERNEL_1, CONFIG_ENTROPY_INIT_PRIORITY,
		      &driver_api);
