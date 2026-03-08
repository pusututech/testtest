# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)
target_sources(app PRIVATE mcu_ta202.c)
target_sources(app PRIVATE ota_main.c)
target_sources(app PRIVATE porting.c)
target_sources(app PRIVATE crc.c)
target_sources(app PRIVATE md5.c)