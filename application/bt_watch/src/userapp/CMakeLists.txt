# SPDX-License-Identifier: Apache-2.0

zephyr_include_directories(.)

target_sources(app PRIVATE userapp.c)
target_sources(app PRIVATE noise_cancel.c)
target_sources(app PRIVATE my_fs.c)
target_sources(app PRIVATE user_app_led.c)
target_sources(app PRIVATE sct_hw_version.c)
target_sources(app PRIVATE ver.c)
target_sources(app PRIVATE audio_record_t.c)
target_sources(app PRIVATE mic_recorder.c)
target_sources(app PRIVATE record_thread.c)
target_sources(app PRIVATE factory_mode.c)
# target_sources(app PRIVATE userapp_view.c)
target_sources(app PRIVATE user_imu_lsm6dsow.c)
