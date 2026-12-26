/*
 * SPDX-FileCopyrightText: 2026 TiaC Systems
 * SPDX-License-Identifier: Apache-2.0
 *
 * The compiler does all the checks, against the final devicetree of the build.
 * The overlay in boards/ says which I2C controller the sensors have to be on.
 */

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/sys/util.h>

#define BME280 DT_NODELABEL(grove_bme280_gbme_sensor)
#define BMP280 DT_NODELABEL(grove_bmp280_gbmp_sensor)
#define DPS310 DT_NODELABEL(grove_dps310_gdps_sensor)

#define EXPECTED_BUS DT_PHANDLE(DT_PATH(zephyr_user), expected_bus)

#define CHECK_SENSOR(node, compat, address)                                                        \
	BUILD_ASSERT(DT_NODE_HAS_COMPAT(node, compat), "wrong compatible");                        \
	BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(node), "the sensor is disabled");                     \
	BUILD_ASSERT(DT_SAME_NODE(DT_BUS(node), EXPECTED_BUS), "wrong I2C controller");            \
	BUILD_ASSERT(DT_REG_ADDR(node) == (address), "wrong I2C address")

BUILD_ASSERT(DT_NODE_HAS_STATUS_OKAY(EXPECTED_BUS), "the I2C controller is disabled");

#if defined(CONFIG_SHIELD_GROVE_BME280)
CHECK_SENSOR(BME280, bosch_bme280, CONFIG_TEST_BME280_ADDRESS);
BUILD_ASSERT(IS_ENABLED(CONFIG_BME280), "the driver is not enabled");
#endif

#if defined(CONFIG_SHIELD_GROVE_BMP280)
CHECK_SENSOR(BMP280, bosch_bme280, CONFIG_TEST_BMP280_ADDRESS);
BUILD_ASSERT(IS_ENABLED(CONFIG_BME280), "the driver is not enabled");
#endif

#if defined(CONFIG_SHIELD_GROVE_DPS310)
CHECK_SENSOR(DPS310, infineon_dps310, CONFIG_TEST_DPS310_ADDRESS);
BUILD_ASSERT(IS_ENABLED(CONFIG_DPS310), "the driver is not enabled");
#endif

BUILD_ASSERT(IS_ENABLED(CONFIG_SHIELD_GROVE_BME280) || IS_ENABLED(CONFIG_SHIELD_GROVE_BMP280) ||
		     IS_ENABLED(CONFIG_SHIELD_GROVE_DPS310),
	     "there is no sensor to check");

int main(void)
{
	/* Does not link if the driver has no instance for a sensor. */
#if defined(CONFIG_SHIELD_GROVE_BME280)
	if (!device_is_ready(DEVICE_DT_GET(BME280))) {
		return 1;
	}
#endif
#if defined(CONFIG_SHIELD_GROVE_BMP280)
	if (!device_is_ready(DEVICE_DT_GET(BMP280))) {
		return 1;
	}
#endif
#if defined(CONFIG_SHIELD_GROVE_DPS310)
	if (!device_is_ready(DEVICE_DT_GET(DPS310))) {
		return 1;
	}
#endif
	return 0;
}
