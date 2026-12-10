set(shared "${CMAKE_CURRENT_LIST_DIR}/../../../main")
if(M7_PARTITIONS)
    set(switching_requires app_update)
endif()
idf_component_register(
    SRCS "${shared}/app_main.cpp" "${shared}/board.cpp" "${shared}/net.cpp"
         "${shared}/aap.cpp" "${shared}/video.cpp" "${shared}/demo.cpp" "stopwatch.cpp"
    INCLUDE_DIRS "${shared}" "."
    REQUIRES LovyanGFX esp_wifi esp_netif esp_event nvs_flash mbedtls esp_timer fatfs
             esp_driver_gpio esp_driver_i2c esp_driver_usb_serial_jtag esp_lcd lwip ${switching_requires}
    EMBED_FILES "${shared}/demo.h264")
target_compile_definitions(${COMPONENT_LIB} PRIVATE MININAV_STOPWATCH=1)
if(M7_PARTITIONS)
    target_compile_definitions(${COMPONENT_LIB} PRIVATE MININAV_M7_SWITCHING=1)
endif()
