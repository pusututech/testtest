# Install script for directory: D:/works/SDK/3085s/GJ_NEW_SDK/bootloader

# Set the install prefix
if(NOT DEFINED CMAKE_INSTALL_PREFIX)
  set(CMAKE_INSTALL_PREFIX "C:/Program Files (x86)/Zephyr-Kernel")
endif()
string(REGEX REPLACE "/$" "" CMAKE_INSTALL_PREFIX "${CMAKE_INSTALL_PREFIX}")

# Set the install configuration name.
if(NOT DEFINED CMAKE_INSTALL_CONFIG_NAME)
  if(BUILD_TYPE)
    string(REGEX REPLACE "^[^A-Za-z0-9_]+" ""
           CMAKE_INSTALL_CONFIG_NAME "${BUILD_TYPE}")
  else()
    set(CMAKE_INSTALL_CONFIG_NAME "")
  endif()
  message(STATUS "Install configuration: \"${CMAKE_INSTALL_CONFIG_NAME}\"")
endif()

# Set the component getting installed.
if(NOT CMAKE_INSTALL_COMPONENT)
  if(COMPONENT)
    message(STATUS "Install component: \"${COMPONENT}\"")
    set(CMAKE_INSTALL_COMPONENT "${COMPONENT}")
  else()
    set(CMAKE_INSTALL_COMPONENT)
  endif()
endif()

# Is this installation the result of a crosscompile?
if(NOT DEFINED CMAKE_CROSSCOMPILING)
  set(CMAKE_CROSSCOMPILING "TRUE")
endif()

# Set default install directory permissions.
if(NOT DEFINED CMAKE_OBJDUMP)
  set(CMAKE_OBJDUMP "D:/Actions/ZEPHYR_SDK/1.05/gcc-arm-none-eabi-9-2020-q2-update-win32/bin/arm-none-eabi-objdump.exe")
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for each subdirectory.
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/arch/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/lib/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/soc/arm/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/boards/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/subsys/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/drivers/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/cmsis/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/fatfs/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/lvgl/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/aicxtek/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/mbedtls/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/segger/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/tinycrypt/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/littlefs/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/base/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/system/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/audio/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/media/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/ota/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/bluetooth/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/display/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/usb/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/modules/sensor/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/kernel/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/cmake/flash/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/cmake/usage/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/cmake/reports/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/recovery/outdir/ats3089c_dev_watch/zephyr/framework/cmake_install.cmake")

endif()

