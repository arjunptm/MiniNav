set(shared "${CMAKE_CURRENT_LIST_DIR}/../../../main")
idf_component_register(
    SRCS "${shared}/app_main.cpp" "${shared}/board.cpp" "${shared}/net.cpp"
         "${shared}/aap.cpp" "${shared}/video.cpp" "${shared}/demo.cpp" "stopwatch.cpp"
    INCLUDE_DIRS "${shared}" "."
    REQUIRES LovyanGFX esp_wifi esp_netif esp_event nvs_flash mbedtls esp_timer fatfs
             esp_driver_gpio esp_driver_i2c esp_driver_usb_serial_jtag esp_lcd lwip
    EMBED_FILES "${shared}/demo.h264")
target_compile_definitions(${COMPONENT_LIB} PRIVATE MININAV_STOPWATCH=1)
set(C152_STRIP_EXPERIMENT "off" CACHE STRING "Instrumented C152 DMA strip count (off, 2 or 1)")
if(NOT C152_STRIP_EXPERIMENT STREQUAL "off")
    if(NOT C152_STRIP_EXPERIMENT MATCHES "^[12]$")
        message(FATAL_ERROR "C152_STRIP_EXPERIMENT must be off, 2 or 1")
    endif()
    target_compile_definitions(${COMPONENT_LIB} PRIVATE C152_STRIPS=${C152_STRIP_EXPERIMENT})
endif()
