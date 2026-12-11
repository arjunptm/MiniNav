cmake_minimum_required(VERSION 3.16)
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../../components/LovyanGFX")
set(SDKCONFIG_DEFAULTS "${CMAKE_CURRENT_LIST_DIR}/../../sdkconfig.defaults;${CMAKE_CURRENT_LIST_DIR}/sdkconfig.defaults")
set(M7_PARTITIONS "" CACHE FILEPATH "Shared partition CSV for the StopWatch switching prototype")
if(M7_PARTITIONS)
    if(NOT EXISTS "${M7_PARTITIONS}")
        message(FATAL_ERROR "M7_PARTITIONS must point to the shared prototype CSV")
    endif()
    file(TO_CMAKE_PATH "${M7_PARTITIONS}" M7_PARTITIONS_PATH)
    set(M7_DEFAULTS "${CMAKE_BINARY_DIR}/sdkconfig.m7")
    file(WRITE "${M7_DEFAULTS}"
        "CONFIG_PARTITION_TABLE_CUSTOM_FILENAME=\"${M7_PARTITIONS_PATH}\"\n"
        "CONFIG_BOOTLOADER_APP_ROLLBACK_ENABLE=y\n"
        "# CONFIG_BOOTLOADER_SKIP_VALIDATE_ON_POWER_ON is not set\n")
    list(APPEND SDKCONFIG_DEFAULTS "${M7_DEFAULTS}")
endif()
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(mininav_stopwatch)
