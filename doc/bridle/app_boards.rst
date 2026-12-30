.. _app_boards:

Board support
#############

.. contents::
   :local:
   :depth: 2

The |BRIDLE| provides board definitions for all |TIAC| devices.
In addition, you can define custom boards.

.. _gs_programming_board_names:

Board names
***********

The following tables list all boards and build targets for |TIAC|
hardware platforms.

Boards included in tiac-zephyr
==============================

The following boards are defined in the :file:`zephyr/boards/` folder.
Also see the |zephyr:boards| section in the |ZEPHYR| documentation.
Bridle provides some standard board extensions. For more details, see
the :ref:`boards-extensions` section in this documentation.

+-------------------+------------------------------------+------------------------------------------------+
| Hardware platform | Board name                         | Build target                                   |
+===================+====================================+================================================+
| Native            | |zephyr:board:native_sim|          | | ``native_sim``                               |
|                   |                                    | | ``native_sim/native/64``                     |
+-------------------+------------------------------------+------------------------------------------------+
| Emulator          | |zephyr:board:qemu_x86|            | | ``qemu_x86``                                 |
|                   |                                    | | ``qemu_x86_64``                              |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_cortex_r5|      | ``qemu_cortex_r5``                             |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_cortex_m0|      | ``qemu_cortex_m0``                             |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_cortex_m3|      | ``qemu_cortex_m3``                             |
|                   +------------------------------------+------------------------------------------------+
|                   | ARM Cortex-A9 Emulation            | ``qemu_cortex_a9``                             |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_cortex_a53|     | ``qemu_cortex_a53``                            |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_arc|            | ``qemu_arc``                                   |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_malta|          | ``qemu_malta``                                 |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_riscv32e|       | ``qemu_riscv32e``                              |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_riscv32|        | | ``qemu_riscv32``                             |
|                   |                                    | | ``qemu_riscv32_xip``                         |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_riscv64|        | ``qemu_riscv64``                               |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_xtensa|         | | ``qemu_xtensa_dc233c``                       |
|                   |                                    | | ``qemu_xtensa_dc233c_mmu``                   |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_leon3|          | ``qemu_leon3``                                 |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:qemu_rx|             | ``qemu_rx``                                    |
+-------------------+------------------------------------+------------------------------------------------+
| Virtualization    | |zephyr:board:qemu_kvm_arm64|      | ``qemu_kvm_arm64``                             |
+-------------------+------------------------------------+------------------------------------------------+
| ATSAMD21G18A      | |zephyr:board:arduino_zero|        | | ``arduino_zero``                             |
|                   |                                    | | ``arduino_zero/samd21g18a``                  |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:arduino_zero|        | | ``arduino_zero/samd21g18a/bbe``              |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:seeeduino_xiao|      | | ``seeeduino_xiao``                           |
|                   |                                    | | ``seeeduino_xiao/samd21g18a``                |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:seeeduino_xiao|      | | ``seeeduino_xiao/samd21g18a/bbe``            |
+-------------------+------------------------------------+------------------------------------------------+
| EFR32MG24         | |zephyr:board:xiao_mg24|           | | ``xiao_mg24``                                |
|                   |                                    | | ``xiao_mg24/efr32mg24b220f1536im48``         |
+-------------------+------------------------------------+------------------------------------------------+
| ESP32-C3          | |zephyr:board:xiao_esp32c3|        | | ``xiao_esp32c3``                             |
|                   |                                    | | ``xiao_esp32c3/esp32c3``                     |
+-------------------+------------------------------------+------------------------------------------------+
| ESP32-C5          | |zephyr:board:xiao_esp32c5|        | | ``xiao_esp32c5/esp32c5/hpcore``              |
|                   |                                    | | ``xiao_esp32c5/esp32c5/lpcore``              |
+-------------------+------------------------------------+------------------------------------------------+
| ESP32-C6          | |zephyr:board:xiao_esp32c6|        | | ``xiao_esp32c6/esp32c6/hpcore``              |
|                   |                                    | | ``xiao_esp32c6/esp32c6/lpcore``              |
+-------------------+------------------------------------+------------------------------------------------+
| ESP32-S3          | |zephyr:board:xiao_esp32s3|        | | ``xiao_esp32s3/esp32s3/appcpu``              |
|                   |                                    | | ``xiao_esp32s3/esp32s3/procpu``              |
|                   |                                    | | ``xiao_esp32s3/esp32s3/procpu/sense``        |
+-------------------+------------------------------------+------------------------------------------------+
| i.MX RT1010       | |zephyr:board:mimxrt1010_evk|      | | ``mimxrt1010_evk``                           |
|                   |                                    | | ``mimxrt1010_evk/mimxrt1011``                |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:mimxrt1010_evk|      | | ``mimxrt1010_evk/mimxrt1011/bbe``            |
+-------------------+------------------------------------+------------------------------------------------+
| i.MX RT1060       | |zephyr:board:mimxrt1060_evk|      | | ``mimxrt1060_evk/mimxrt1062/hyperflash``     |
|                   |                                    | | ``mimxrt1060_evk/mimxrt1062/qspi``           |
|                   |                                    | | ``mimxrt1060_evk@C/mimxrt1062/qspi``         |
|                   |                                    | | ``mimxrt1060_evk@B/mimxrt1062/qspi``         |
|                   |                                    | | ``mimxrt1060_evk@A/mimxrt1062/qspi``         |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:mimxrt1060_evk|      | | ``mimxrt1060_evk/mimxrt1062/hyperflash/bbe`` |
|                   |                                    | | ``mimxrt1060_evk/mimxrt1062/qspi/bbe``       |
|                   |                                    | | ``mimxrt1060_evk@C/mimxrt1062/qspi/bbe``     |
|                   |                                    | | ``mimxrt1060_evk@B/mimxrt1062/qspi/bbe``     |
|                   |                                    | | ``mimxrt1060_evk@A/mimxrt1062/qspi/bbe``     |
+-------------------+------------------------------------+------------------------------------------------+
| i.MX RT1170 (CM7) | | |zephyr:board:mimxrt1170_evk|    | | ``mimxrt1170_evk/mimxrt1176/cm4``            |
|                   +------------------------------------+ | ``mimxrt1170_evk/mimxrt1176/cm7``            |
|                   | | |bridle:board:mimxrt1170_evk|    | | ``mimxrt1170_evk@A/mimxrt1176/cm4``          |
|                   |                                    | | ``mimxrt1170_evk@A/mimxrt1176/cm7``          |
+-------------------+------------------------------------+------------------------------------------------+
| nRF52840          | |zephyr:board:nrf52840dk_nrf52840| | ``nrf52840dk/nrf52840``                        |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:nrf9160dk_nrf52840|  | ``nrf9160dk/nrf52840``                         |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:xiao_ble|            | | ``xiao_ble``                                 |
|                   |                                    | | ``xiao_ble/nrf52840``                        |
|                   |                                    | | ``xiao_ble/nrf52840/sense``                  |
+-------------------+------------------------------------+------------------------------------------------+
| nRF54L            | |zephyr:board:xiao_nrf54l15|       | | ``xiao_nrf54l15/nrf54l15/cpuapp``            |
|                   |                                    | | ``xiao_nrf54l15/nrf54l15/cpuflpr``           |
|                   |                                    | | ``xiao_nrf54l15/nrf54l15/cpuflpr/xip``       |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:xiao_nrf54lm20a|     | | ``xiao_nrf54lm20a/nrf54lm20a/cpuapp``        |
|                   |                                    | | ``xiao_nrf54lm20a/nrf54lm20a/cpuflpr``       |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:xiao_nrf54lm20b|     | | ``xiao_nrf54lm20b/nrf54lm20b/cpuapp``        |
+-------------------+------------------------------------+------------------------------------------------+
| nRF9160           | |zephyr:board:nrf9160dk_nrf9160|   | | ``nrf9160dk/nrf9160``                        |
|                   |                                    | | ``nrf9160dk/nrf9160/ns``                     |
+-------------------+------------------------------------+------------------------------------------------+
| RA4M1             | |zephyr:board:xiao_ra4m1|          | | ``xiao_ra4m1``                               |
|                   |                                    | | ``xiao_ra4m1/r7fa4m1ab3cne``                 |
+-------------------+------------------------------------+------------------------------------------------+
| RP2040            | |zephyr:board:rpi_pico|            | | ``rpi_pico``                                 |
|                   |                                    | | ``rpi_pico/rp2040``                          |
|                   |                                    | | ``rpi_pico/rp2040/mcuboot``                  |
|                   |                                    | | ``rpi_pico/rp2040/w``                        |
|                   |                                    | | ``rpi_pico/rp2040/w/mcuboot``                |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:rpi_pico|            | | ``rpi_pico/rp2040/bbe``                      |
|                   |                                    | | ``rpi_pico/rp2040/mcuboot/bbe``              |
|                   |                                    | | ``rpi_pico/rp2040/w/bbe``                    |
|                   |                                    | | ``rpi_pico/rp2040/w/mcuboot/bbe``            |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:xiao_rp2040|         | | ``xiao_rp2040``                              |
|                   |                                    | | ``xiao_rp2040/rp2040``                       |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:xiao_rp2040|         | | ``xiao_rp2040/rp2040/bbe``                   |
+-------------------+------------------------------------+------------------------------------------------+
| RP2350            | |zephyr:board:rpi_pico2|           | | ``rpi_pico2/rp2350a/hazard3_0``              |
|                   |                                    | | ``rpi_pico2/rp2350a/m33_0``                  |
|                   |                                    | | ``rpi_pico2/rp2350a/m33_0/mcuboot``          |
|                   |                                    | | ``rpi_pico2/rp2350a/m33_0/w``                |
|                   |                                    | | ``rpi_pico2/rp2350a/m33_0/w/mcuboot``        |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:rpi_pico2|           | | ``rpi_pico2/rp2350a/hazard3_0/bbe``          |
|                   |                                    | | ``rpi_pico2/rp2350a/m33_0/bbe``              |
|                   |                                    | | ``rpi_pico2/rp2350a/m33_0/mcuboot/bbe``      |
|                   |                                    | | ``rpi_pico2/rp2350a/m33_0/w/bbe``            |
|                   |                                    | | ``rpi_pico2/rp2350a/m33_0/w/mcuboot/bbe``    |
|                   +------------------------------------+------------------------------------------------+
|                   | |zephyr:board:xiao_rp2350|         | | ``xiao_rp2350/rp2350a/hazard3_0``            |
|                   |                                    | | ``xiao_rp2350/rp2350a/m33_0``                |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:xiao_rp2350|         | | ``xiao_rp2350/rp2350a/hazard3_0/bbe``        |
|                   |                                    | | ``xiao_rp2350/rp2350a/m33_0/bbe``            |
+-------------------+------------------------------------+------------------------------------------------+
| STM32C5A3CG       | |zephyr:board:xiao_stm32c5|        | | ``xiao_stm32c5``                             |
|                   |                                    | | ``xiao_stm32c5/stm32c5a3xx``                 |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:xiao_stm32c5|        | | ``xiao_stm32c5/stm32c5a3xx/bbe``             |
+-------------------+------------------------------------+------------------------------------------------+
| STM32F303RE       | |zephyr:board:nucleo_f303re|       | | ``nucleo_f303re``                            |
|                   |                                    | | ``nucleo_f303re/stm32f303xe``                |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:nucleo_f303re|       | | ``nucleo_f303re/stm32f303xe/bbe``            |
+-------------------+------------------------------------+------------------------------------------------+
| STM32F401RE       | |zephyr:board:nucleo_f401re|       | | ``nucleo_f401re``                            |
|                   |                                    | | ``nucleo_f401re/stm32f401xe``                |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:nucleo_f401re|       | | ``nucleo_f401re/stm32f401xe/bbe``            |
+-------------------+------------------------------------+------------------------------------------------+
| STM32F413ZH       | |zephyr:board:nucleo_f413zh|       | | ``nucleo_f413zh``                            |
|                   |                                    | | ``nucleo_f413zh/stm32f413xx``                |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:nucleo_f413zh|       | | ``nucleo_f413zh/stm32f413xx/bbe``            |
+-------------------+------------------------------------+------------------------------------------------+
| STM32F746ZG       | |zephyr:board:nucleo_f746zg|       | | ``nucleo_f746zg``                            |
|                   |                                    | | ``nucleo_f746zg/stm32f746xx``                |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:nucleo_f746zg|       | | ``nucleo_f746zg/stm32f746xx/bbe``            |
+-------------------+------------------------------------+------------------------------------------------+
| STM32F767ZI       | |zephyr:board:nucleo_f767zi|       | | ``nucleo_f767zi``                            |
|                   |                                    | | ``nucleo_f767zi/stm32f767xx``                |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:nucleo_f767zi|       | | ``nucleo_f767zi/stm32f767xx/bbe``            |
+-------------------+------------------------------------+------------------------------------------------+
| STM32L496ZG       | |zephyr:board:nucleo_l496zg|       | | ``nucleo_l496zg``                            |
|                   |                                    | | ``nucleo_l496zg/stm32l496xx``                |
|                   +------------------------------------+------------------------------------------------+
|                   | |bridle:board:nucleo_l496zg|       | | ``nucleo_l496zg/stm32l496xx/bbe``            |
+-------------------+------------------------------------+------------------------------------------------+


Boards included in tiac-bridle
==============================

The following boards are defined in the :file:`bridle/boards/` folder.
Also see the :ref:`boards` section in this documentation.

+-------------------+------------------------------------------+-------------------------------------------------+
| Hardware platform | Board name                               | Build target                                    |
+===================+==========================================+=================================================+
| APM32F103Cx       | |bridle:board:weact_bluepillplus|        | | ``weact_bluepillplus_apm32f103c8``            |
|                   |                                          | | ``weact_bluepillplus_apm32f103cb``            |
+-------------------+------------------------------------------+-------------------------------------------------+
| ATSAMD21G18A      | |bridle:board:xiao_samd21|               | | ``xiao_samd21``                               |
|                   |                                          | | ``xiao_samd21/samd21g18a``                    |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:seeeduino_cm0|             | | ``seeeduino_cm0``                             |
|                   |                                          | | ``seeeduino_cm0/samd21g18a``                  |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:seeeduino_lotus|           | | ``seeeduino_lotus``                           |
|                   |                                          | | ``seeeduino_lotus/samd21g18a``                |
+-------------------+------------------------------------------+-------------------------------------------------+
| CH32F103Cx        | |bridle:board:weact_bluepillplus|        | | ``weact_bluepillplus_ch32f103c6``             |
|                   |                                          | | ``weact_bluepillplus_ch32f103c8``             |
+-------------------+                                          +-------------------------------------------------+
| CH32V103Cx        |                                          | | ``weact_bluepillplus_ch32v103c6``             |
|                   |                                          | | ``weact_bluepillplus_ch32v103c8``             |
+-------------------+                                          +-------------------------------------------------+
| CH32V203Cx        |                                          | | ``weact_bluepillplus_ch32v203c6``             |
|                   |                                          | | ``weact_bluepillplus_ch32v203c8``             |
+-------------------+                                          +-------------------------------------------------+
| GD32F103Cx        |                                          | | ``weact_bluepillplus_gd32f103c8``             |
|                   |                                          | | ``weact_bluepillplus_gd32f103cb``             |
+-------------------+                                          +-------------------------------------------------+
| GD32F303CC        |                                          | | ``weact_bluepillplus_gd32f303cc``             |
+-------------------+------------------------------------------+-------------------------------------------------+
| nRF52840          | |bridle:board:coffeecaller_nrf52|        | ``coffeecaller_nrf52``                          |
+-------------------+------------------------------------------+-------------------------------------------------+
| RP2040            | |bridle:board:cytron_maker_nano_rp2040|  | | ``cytron_maker_nano_rp2040``                  |
|                   |                                          | | ``cytron_maker_nano_rp2040/rp2040``           |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:cytron_maker_pi_rp2040|    | | ``cytron_maker_pi_rp2040``                    |
|                   |                                          | | ``cytron_maker_pi_rp2040/rp2040``             |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:mini_usb_rp2040|           | | ``mini_usb_rp2040``                           |
|                   |                                          | | ``mini_usb_rp2040/rp2040``                    |
|                   |                                          | | ``mini_usb_rp2040@16mb/rp2040``               |
|                   |                                          | | ``mini_usb_rp2040@chipled/rp2040``            |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:picoboy|                   | | ``picoboy``                                   |
|                   |                                          | | ``picoboy/rp2040``                            |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:picoboy_color|             | | ``picoboy_color``                             |
|                   |                                          | | ``picoboy_color/rp2040``                      |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:waveshare_rp2040_eth|      | | ``waveshare_rp2040_eth``                      |
|                   |                                          | | ``waveshare_rp2040_eth/rp2040``               |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:waveshare_rp2040_geek|     | | ``waveshare_rp2040_geek``                     |
|                   |                                          | | ``waveshare_rp2040_geek/rp2040``              |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:waveshare_rp2040_lcd_0_96| | | ``waveshare_rp2040_lcd_0_96``                 |
|                   |                                          | | ``waveshare_rp2040_lcd_0_96/rp2040``          |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:waveshare_rp2040_matrix|   | | ``waveshare_rp2040_matrix``                   |
|                   |                                          | | ``waveshare_rp2040_matrix/rp2040``            |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:waveshare_rp2040_one|      | | ``waveshare_rp2040_one``                      |
|                   |                                          | | ``waveshare_rp2040_one/rp2040``               |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:waveshare_rp2040_plus|     | | ``waveshare_rp2040_plus``                     |
|                   |                                          | | ``waveshare_rp2040_plus/rp2040``              |
|                   |                                          | | ``waveshare_rp2040_plus@16mb``                |
|                   |                                          | | ``waveshare_rp2040_plus@16mb/rp2040``         |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:waveshare_rp2040_tiny|     | | ``waveshare_rp2040_tiny``                     |
|                   |                                          | | ``waveshare_rp2040_tiny/rp2040``              |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:waveshare_rp2040_zero|     | | ``waveshare_rp2040_zero``                     |
|                   |                                          | | ``waveshare_rp2040_zero/rp2040``              |
+-------------------+------------------------------------------+-------------------------------------------------+
| RP2350            | |bridle:board:cytron_motion_2350_pro|    | | ``cytron_motion_2350_pro/rp2350a/hazard3_0``  |
|                   |                                          | | ``cytron_motion_2350_pro/rp2350a/m33_0``      |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:mini_usb_rp2350|           | | ``mini_usb_rp2350/rp2350a/hazard3_0``         |
|                   |                                          | | ``mini_usb_rp2350/rp2350a/m33_0``             |
|                   |                                          | | ``mini_usb_rp2350@16mb/rp2350a/hazard3_0``    |
|                   |                                          | | ``mini_usb_rp2350@16mb/rp2350a/m33_0``        |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:picoboy_color_plus|        | | ``picoboy_color_plus/rp2350a/hazard3_0``      |
|                   |                                          | | ``picoboy_color_plus/rp2350a/m33_0``          |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:waveshare_rp2350_can|      | | ``waveshare_rp2350_can/rp2350a/hazard3_0``    |
|                   |                                          | | ``waveshare_rp2350_can/rp2350a/m33_0``        |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:waveshare_rp2350_matrix|   | | ``waveshare_rp2350_matrix/rp2350a/hazard3_0`` |
|                   |                                          | | ``waveshare_rp2350_matrix/rp2350a/m33_0``     |
+-------------------+------------------------------------------+-------------------------------------------------+
| STM32F030C8       | |bridle:board:vccgnd_bluepill|           | | ``vccgnd_bluepill_stm32f030c8``               |
+-------------------+                                          +-------------------------------------------------+
| STM32F051C8       |                                          | | ``vccgnd_bluepill_stm32f051c8``               |
+-------------------+                                          +-------------------------------------------------+
| STM32F072Cx       |                                          | | ``vccgnd_bluepill_stm32f072c8``               |
|                   |                                          | | ``vccgnd_bluepill_stm32f072cb``               |
+-------------------+                                          +-------------------------------------------------+
| STM32F103Cx       |                                          | | ``vccgnd_bluepill_stm32f103c8``               |
|                   |                                          | | ``vccgnd_bluepill_stm32f103cb``               |
|                   +------------------------------------------+-------------------------------------------------+
|                   | |bridle:board:weact_bluepillplus|        | | ``weact_bluepillplus_stm32f103c8``            |
|                   |                                          | | ``weact_bluepillplus_stm32f103cb``            |
+-------------------+------------------------------------------+-------------------------------------------------+
| STM32F777NI       | |bridle:board:magpie_f777ni|             | ``magpie_f777ni``                               |
+-------------------+------------------------------------------+-------------------------------------------------+


Shield names
************

The following tables list all shields and build targets for |TIAC|
hardware platforms.

Shields included in tiac-bridle
===============================

The following shields are defined in the :file:`bridle/boards/shields/` folder.
Also see the :ref:`boards-shields` section in this documentation.

The Grove base shields and the shields for Grove buttons, LEDs and sensors
are used in a :ref:`rig <rigs4zephyr>`,
with ``-DRIG`` instead of ``--shield``. Their pages show how.

+------------------------------------------+------------------------------------------------+----------------------------------------+
| Hardware platform                        | Shield name                                    | Build target                           |
+==========================================+================================================+========================================+
| Common for testing                       | :ref:`loopback_test_shield`                    | | ``loopback_test``                    |
|                                          |                                                | | ``loopback_test_tmph``               |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| Common for (new) chip support            | :ref:`sc16is75x_bb_shield`                     | | ``cjmcu_750_i2c``                    |
|                                          |                                                | | ``cjmcu_750_i2c_noirq``              |
| - NXP_ SC16IS750_                        |                                                | | ``cjmcu_750_spi``                    |
| - NXP_ SC16IS752_                        |                                                | | ``cjmcu_750_spi_noirq``              |
| - NXP_ SC18IS604_                        |                                                | | ``cjmcu_752_i2c``                    |
|                                          |                                                | | ``cjmcu_752_i2c_noirq``              |
|                                          |                                                | | ``cjmcu_752_spi``                    |
|                                          |                                                | | ``cjmcu_752_spi_noirq``              |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | :ref:`x_cjmcu_75x_shield`                      | ``x_cjmcu_75x``                        |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | :ref:`nxp_sc18is604_evb_shield`                | ``nxp_sc18is604_evb``                  |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | :ref:`x_nxp_sc18is604_evb_shield`              | ``x_nxp_sc18is604_evb``                |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | :ref:`tcs_604_ard_shield`                      | | ``tcs_604_ard``                      |
|                                          |                                                | | ``tcs_604_x_grove_testbed``          |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| :ref:`Seeed Studio Grove <grove_shield>` | :ref:`grove_base_shield_rig`                   | | ``grove_base_v1``                    |
|                                          |                                                | | ``grove_base_v2``                    |
|                                          | - :ref:`grove_base_shield_v2`                  | | ``grove_base_rpipico_v1``            |
|                                          | - :ref:`grove_base_shield_v13`                 | | ``grove_base_xiao_v1``               |
|                                          | - :ref:`grove_base_shield_v12`                 |                                        |
|                                          | - :ref:`grove_rpipico_shield_v1`               |                                        |
|                                          | - :ref:`grove_base_shield_xiao_v1`             |                                        |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | :ref:`grove_button_shield`                     | | ``grove_btn``                        |
|                                          |                                                | | ``grove_dual_button``                |
|                                          | - :ref:`grove_button_v1`                       | | ``grove_led_button``                 |
|                                          | - :ref:`grove_dual_button_v1`                  |                                        |
|                                          | - :ref:`grove_button_led_v1`                   |                                        |
|                                          |                                                |                                        |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | :ref:`grove_led_shield`                        | | ``grove_led``                        |
|                                          |                                                | | ``grove_pwm_led``                    |
|                                          | - :ref:`grove_led_button_v1`                   |                                        |
|                                          | - :ref:`grove_led_socket_kit_v1`               |                                        |
|                                          | - :ref:`grove_purple_led_v1`                   |                                        |
|                                          | - :ref:`grove_variable_color_led_v1`           |                                        |
|                                          |                                                |                                        |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | :ref:`grove_sensor_shield`                     | | ``grove_bme280``                     |
|                                          |                                                | | ``grove_bmp280``                     |
|                                          | - :ref:`grove_sens_bme280_v1`                  | | ``grove_dps310``                     |
|                                          | - :ref:`grove_sens_bmp280_v1`                  |                                        |
|                                          | - :ref:`grove_sens_dps310_v1`                  |                                        |
|                                          |                                                |                                        |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | :ref:`x_grove_testbed_shield`                  | ``x_grove_testbed``                    |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| :ref:`rpi_pico_bb_shield`                | |GeeekPi Pico Breadboard Kit|                  | ``geeekpi_pico_bb``                    |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |GeeekPi Pico Breadboard Kit Plus|             | ``geeekpi_pico_bb_plus``               |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| :ref:`rpi_pico_clock_shield`             | |Waveshare Pico Clock Green|                   | ``waveshare_pico_clock_green``         |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| :ref:`rpi_pico_lcd_shield`               | |PiMoroni Pico LCD 1.44|                       | ``pimoroni_pico_lcd_1_44``             |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |PiMoroni Pico LCD 2|                          | ``pimoroni_pico_lcd_2``                |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |Spotpear Pico LCD 1.54|                       | ``spotpear_pico_lcd_1_54``             |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |Waveshare Pico LCD 0.96|                      | ``waveshare_pico_lcd_0_96``            |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |Waveshare Pico LCD 1.14|                      | ``waveshare_pico_lcd_1_14``            |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |Waveshare Pico LCD 1.3|                       | ``waveshare_pico_lcd_1_3``             |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |Waveshare Pico LCD 1.44|                      | ``waveshare_pico_lcd_1_44``            |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |Waveshare Pico LCD 1.8|                       | ``waveshare_pico_lcd_1_8``             |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |Waveshare Pico LCD 2|                         | ``waveshare_pico_lcd_2``               |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |Waveshare Pico ResTouch LCD 2.8|              | ``waveshare_pico_restouch_lcd_2_8``    |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |Waveshare Pico ResTouch LCD 3.5|              | ``waveshare_pico_restouch_lcd_3_5``    |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| :ref:`rpi_pico_led_shield`               | |SeenGreat Pico RGB Matrix Panel Expansion S1| | ``seengreat_pico_rgb_matrix_pes1``     |
|                                          +------------------------------------------------+----------------------------------------+
|                                          | |Waveshare Pico RGB LED|                       | ``waveshare_pico_rgb_led``             |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| :ref:`rpi_pico_test_shield`              | |Spotpear Pico ALL GPIO TEST|                  | ``spotpear_pico_test``                 |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| :ref:`waveshare_lcd_modules`             | |Waveshare 2.4 LCD|                            | ``waveshare_2_4_lcd``                  |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| :ref:`waveshare_pico_10dof_imu_sensor`   | |Waveshare Pico 10-DOF IMU Sensor|             | ``waveshare_pico_10dof_imu_sensor_r2`` |
|                                          |                                                +----------------------------------------+
|                                          |                                                | ``waveshare_pico_10dof_imu_sensor_r1`` |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| :ref:`waveshare_pico_environment_sensor` | |Waveshare Pico Environment Sensor|            | ``waveshare_pico_environment_sensor``  |
+------------------------------------------+------------------------------------------------+----------------------------------------+
| :ref:`seeed_xiao_led_shield`             | |Seeed Studio XIAO (6x10 RGB) MATRIX|          | ``seeed_xiao_6x10_rgb_matrix``         |
+------------------------------------------+------------------------------------------------+----------------------------------------+


Snippet names
*************

The following tables list all snippets and build targets for |TIAC|
hardware platforms.

Snippets included in tiac-bridle
================================

The following snippets are defined in the :file:`bridle/snippets/` folder.
Also see the :ref:`snippets` section in this documentation.

+---------------------+---------------------------------------------+----------------------------------+
| Hardware platform   | Snippet name                                | Build target                     |
+=====================+=============================================+==================================+
| Common for usage    | :ref:`snippet-del-default-aliases`          | ``del-default-aliases``          |
+---------------------+---------------------------------------------+----------------------------------+
| Common for usage    | :ref:`snippet-usb-console`                  | ``usb-console``                  |
+---------------------+---------------------------------------------+----------------------------------+
| Common for usage    | :ref:`snippet-pwm-servo`                    | ``pwm-servo``                    |
+---------------------+---------------------------------------------+----------------------------------+
| Common for testing  | :ref:`snippet-can-timing-adj`               | ``can-timing-adj``               |
+---------------------+---------------------------------------------+----------------------------------+
| Common for testing  | :ref:`snippet-wdt-timing-adj`               | ``wdt-timing-adj``               |
+---------------------+---------------------------------------------+----------------------------------+
| Common for testing  | :ref:`snippet-tstdrv-bldall-display-adj`    | ``tstdrv-bldall-display-adj``    |
+---------------------+---------------------------------------------+----------------------------------+
| Common for testing  | :ref:`snippet-tstdrv-bldall-gpio-adj`       | ``tstdrv-bldall-gpio-adj``       |
+---------------------+---------------------------------------------+----------------------------------+
| Common for testing  | :ref:`snippet-tstdrv-bldall-i2c-adj`        | ``tstdrv-bldall-i2c-adj``        |
+---------------------+---------------------------------------------+----------------------------------+
| Common for testing  | :ref:`snippet-tstdrv-bldall-mfd-adj`        | ``tstdrv-bldall-mfd-adj``        |
+---------------------+---------------------------------------------+----------------------------------+
| Common for testing  | :ref:`snippet-tstdrv-bldall-rtc-adj`        | ``tstdrv-bldall-rtc-adj``        |
+---------------------+---------------------------------------------+----------------------------------+
| Common for testing  | :ref:`snippet-tstdrv-bldall-sensor-adj`     | ``tstdrv-bldall-sensor-adj``     |
+---------------------+---------------------------------------------+----------------------------------+
| Common for testing  | :ref:`snippet-tstdrv-bldall-uart-adj`       | ``tstdrv-bldall-uart-adj``       |
+---------------------+---------------------------------------------+----------------------------------+
| Tweak for setups    | :ref:`snippet-samples-sensor-bme280-tweaks` | ``samples-sensor-bme280-tweaks`` |
+---------------------+---------------------------------------------+----------------------------------+


Custom boards and shields
*************************

Defining your own board or shield is a very common step in application
development, since applications are typically designed to run on boards
that are not directly supported by |ZEPHYR| or |BRIDLE|, given that they
are typically custom designs and not available publicly. To define your
own board or shield, you can use the following |ZEPHYR| guides as reference,
since boards are defined in |BRIDLE| just as they are in the |ZEPHYR|:

* :external+zephyr:ref:`custom_board_definition`
  is a guide to adding your own custom board to the Zephyr build system.
* :external+zephyr:ref:`shields`
  is a complete guide to integrate your own modules as shields.
* :external+zephyr:ref:`board_porting_guide`
  is a complete guide to porting Zephyr to your own board.
* :external+zephyr:ref:`soc_porting_guide`
  is a complete guide to porting Zephyr to your own SoC.
* :external+zephyr:ref:`architecture_porting_guide`
  is a complete guide to porting Zephyr to your own architecture.
