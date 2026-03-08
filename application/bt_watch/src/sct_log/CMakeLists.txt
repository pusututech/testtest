# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)
target_sources(app PRIVATE sct_event_log.c)
target_sources(app PRIVATE sct_misc.c)