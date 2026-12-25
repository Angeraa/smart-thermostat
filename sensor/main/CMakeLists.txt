idf_component_register(SRCS "src/main.c"
                            "src/sensor_reader.c"
                            "src/bme680_sensor.c"
                            "src/network.c"
                            "lib/bsec2/bsec_iaq.c"
                    INCLUDE_DIRS "inc"
                                 "lib/bsec2"
                    REQUIRES nvs_flash esp_wifi driver bt freertos mqtt esp_timer
                             esp-idf-lib__bme680 esp-idf-lib__i2cdev)

target_link_libraries(${COMPONENT_LIB} PRIVATE
                      "${CMAKE_CURRENT_LIST_DIR}/lib/bsec2/libalgobsec.a")
