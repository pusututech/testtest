# SPDX-License-Identifier: Apache-2.0

target_include_directories(app PRIVATE
	.
	include
	sus
)
zephyr_library_import(libopus ${CMAKE_CURRENT_LIST_DIR}/opus/libopus.a)
if(CONFIG_PEN_DEV)
target_link_libraries(app INTERFACE ${CMAKE_CURRENT_LIST_DIR}/tw_spi/libtw_spi_nand_dev.a)
else()
target_link_libraries(app INTERFACE ${CMAKE_CURRENT_LIST_DIR}/tw_spi/libtw_spi.a)
endif()
target_link_libraries(app INTERFACE ${CMAKE_CURRENT_LIST_DIR}/tw_drc/libtw_drc.a)

if(CONFIG_AUDIO_APP)
zephyr_include_directories(
	.
	audio_app

)
endif()

if(CONFIG_USERAPP)
zephyr_include_directories(
	.
	userapp

)
endif()
target_compile_options(app PRIVATE
	-Wno-char-subscripts
#	-Wno-unused-function
#	-Wno-unused-variable
)
add_subdirectory_ifdef(CONFIG_USER_AES_256_GCM encrypt)
add_subdirectory(opus)
add_subdirectory(sus)
add_subdirectory(tw_spi)
add_subdirectory(tw_drc)
add_subdirectory(button)
add_subdirectory(ringbuff_out)
add_subdirectory(mcu_ta202)
add_subdirectory(sct_log)
# add_subdirectory(aily_aac206)
add_subdirectory_ifdef(CONFIG_AILY_AAC206 aily_aac206)


add_subdirectory_ifdef(CONFIG_BT_MAIN_APP libsrc)
add_subdirectory_ifdef(CONFIG_BT_MAIN_APP main)
add_subdirectory_ifdef(CONFIG_BT_PLAYER bt_player)
add_subdirectory_ifdef(CONFIG_BT_CALL_APP btcall)
add_subdirectory_ifdef(CONFIG_TOOL tool)
add_subdirectory_ifdef(CONFIG_OTA_APP ota)
add_subdirectory_ifdef(CONFIG_OTA_RECOVERY_APP ota_recovery)
add_subdirectory_ifdef(CONFIG_LCMUSIC_APP lcmusic)
add_subdirectory_ifdef(CONFIG_LOCAL_PLAYER local_player)
add_subdirectory_ifdef(CONFIG_ALARM_APP alarm)
add_subdirectory_ifdef(CONFIG_CARD_READER_APP card_reader)
add_subdirectory_ifdef(CONFIG_LAUNCHER_APP launcher)
add_subdirectory_ifdef(CONFIG_BT_TRANSMIT bt_transmit)
add_subdirectory_ifdef(CONFIG_UI_MANAGER ui)
add_subdirectory_ifdef(CONFIG_BT_VENDOR vendor)
add_subdirectory_ifdef(CONFIG_BT_LOG_SERVICE bt_log)
add_subdirectory_ifdef(CONFIG_NSM_APP bt_nsm)
add_subdirectory_ifdef(CONFIG_CHARGER_APP charger)
add_subdirectory_ifdef(CONFIG_OTA_PRODUCT_SUPPORT ota_product)
add_subdirectory_ifdef(CONFIG_OTA_BLE_MASTER_SUPPORT ota_product)
add_subdirectory_ifdef(CONFIG_AUDIO_APP audio_app)
add_subdirectory_ifdef(CONFIG_USERAPP userapp)
add_subdirectory_ifdef(CONFIG_USER_COMM_APP user_comm)
