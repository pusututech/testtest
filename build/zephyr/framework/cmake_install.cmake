# Install script for directory: D:/wintools/GITCODE/ast3089_recording_card_for_yandex/local/zephyr/framework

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
  set(CMAKE_OBJDUMP "C:/Actions/ZEPHYR_SDK/1.02/gcc-arm-none-eabi-9-2020-q2-update-win32/bin/arm-none-eabi-objdump.exe")
endif()

if(NOT CMAKE_INSTALL_LOCAL_ONLY)
  # Include the install script for each subdirectory.
  include("D:/wintools/GITCODE/ast3089_recording_card_for_yandex/local/build/zephyr/framework/osal/cmake_install.cmake")
  include("D:/wintools/GITCODE/ast3089_recording_card_for_yandex/local/build/zephyr/framework/audio/cmake_install.cmake")
  include("D:/wintools/GITCODE/ast3089_recording_card_for_yandex/local/build/zephyr/framework/key/cmake_install.cmake")
  include("D:/wintools/GITCODE/ast3089_recording_card_for_yandex/local/build/zephyr/framework/arithmetic/cmake_install.cmake")
  include("D:/wintools/GITCODE/ast3089_recording_card_for_yandex/local/build/zephyr/framework/dsp/cmake_install.cmake")
  include("D:/wintools/GITCODE/ast3089_recording_card_for_yandex/local/build/zephyr/framework/jpeg/cmake_install.cmake")
  include("D:/wintools/GITCODE/ast3089_recording_card_for_yandex/local/build/zephyr/framework/memory/cmake_install.cmake")
  include("D:/wintools/GITCODE/ast3089_recording_card_for_yandex/local/build/zephyr/framework/sensor/cmake_install.cmake")
  include("D:/wintools/GITCODE/ast3089_recording_card_for_yandex/local/build/zephyr/framework/watchdog/cmake_install.cmake")

endif()

