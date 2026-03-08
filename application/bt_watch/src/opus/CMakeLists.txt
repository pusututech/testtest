# SPDX-License-Identifier: Apache-2.0
zephyr_include_directories(include)

zephyr_library_link_libraries(libopus)

zephyr_include_directories(.)

target_sources(app PRIVATE opus_task.c)

