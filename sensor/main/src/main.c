#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "i2cdev.h"
#include "nvs_flash.h"
#include "esp_wifi.h"

#include "sensor_reader.h"
#include "network.h"

void app_main(void)
{
    printf("Starting up!\n");

    // Initialize flash storage using nvs_flash
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        ret = nvs_flash_init();
    }
    if (ret != ESP_OK) {
        printf("Failed to initialize flash storage: %d\n", ret);
        return;
    }
    printf("Flash storage initialized.\n");

    ESP_ERROR_CHECK(i2cdev_init());
    printf("I2C initialized.\n");

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());

    // Start the two FreeRTOS tasks (sensor data collection and the network)
    xTaskCreate(networkTask, "network", 6144, NULL, 5, NULL);
    xTaskCreate(sensorReaderTask, "sensor", 8192, NULL, 5, NULL);
}
