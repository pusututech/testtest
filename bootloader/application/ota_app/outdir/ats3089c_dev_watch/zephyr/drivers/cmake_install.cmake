# Install script for directory: D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/drivers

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
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/console/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/serial/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/gpio/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/dma/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/flash/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/display/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/misc/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/mmc/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/nvram/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/watchdog/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/timer/cmake_install.cmake")
  include("D:/works/SDK/3085s/GJ_NEW_SDK/bootloader/application/ota_app/outdir/ats3089c_dev_watch/zephyr/drivers/pwm/cmake_install.cmake")

endif()

