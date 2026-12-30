/*
 * Copyright (c) 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/device.h>
#include <zephyr/drivers/entropy.h>
#include <zephyr/init.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/sys/util.h>

#include <bridle/boot_number.h>

#if defined(CONFIG_ARCH_POSIX)
#include <nsi_host_trampolines.h>
#endif

LOG_MODULE_REGISTER(boot_number);

static uint64_t number;

#if defined(CONFIG_ARCH_POSIX)

/* The entropy driver of native_sim gives the same numbers at each start. So ask the PC. */
static bool get_random(uint64_t *value)
{
	int file = nsi_host_open("/dev/urandom", 0 /* only read */);
	bool ok;

	if (file < 0) {
		return false;
	}
	ok = nsi_host_read(file, value, sizeof(*value)) == sizeof(*value);
	(void)nsi_host_close(file);

	return ok;
}

#elif defined(CONFIG_ENTROPY_HAS_DRIVER) && DT_HAS_CHOSEN(zephyr_entropy)

/* sys_rand_get() does not tell if the driver has an error. */
static bool get_random(uint64_t *value)
{
	const struct device *driver = DEVICE_DT_GET(DT_CHOSEN(zephyr_entropy));

	return device_is_ready(driver) &&
	       entropy_get_entropy(driver, (uint8_t *)value, sizeof(*value)) == 0;
}

#else

static bool get_random(uint64_t *value)
{
	ARG_UNUSED(value);

	return false;
}

#endif

static int make_number(void)
{
	uint64_t value;

	if (!get_random(&value)) {
		LOG_WRN("No random numbers: the number of the start is not unique");
		value = k_cycle_get_32();
	}
	number = MAX(value & BIT64_MASK(48), 1);

	return 0;
}

/*
 * Most entropy drivers are ready before this. One that needs Bluetooth is not: it works only after
 * bt_enable(). Then the log has the warning.
 */
SYS_INIT(make_number, POST_KERNEL, 99);

uint64_t boot_number_get(void)
{
	return number;
}
