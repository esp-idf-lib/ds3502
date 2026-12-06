#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>
#include <ds3502.h>

#if defined(CONFIG_EXAMPLE_DS3502_ADDR_1)
#define ADDR DS3502_ADDR_1
#elif defined(CONFIG_EXAMPLE_DS3502_ADDR_2)
#define ADDR DS3502_ADDR_2
#elif defined(CONFIG_EXAMPLE_DS3502_ADDR_3)
#define ADDR DS3502_ADDR_3
#else
#define ADDR DS3502_ADDR_0
#endif

static const char *TAG = "ds3502_example";

static void demo(void *pvParameters)
{
    i2c_dev_t dev;

    memset(&dev, 0, sizeof(i2c_dev_t));

    ESP_ERROR_CHECK(ds3502_init_desc(&dev, ADDR, 0, CONFIG_EXAMPLE_I2C_MASTER_SDA, CONFIG_EXAMPLE_I2C_MASTER_SCL));
    ESP_ERROR_CHECK(ds3502_init(&dev));

    uint8_t pos = 0;
    ESP_ERROR_CHECK(ds3502_get(&dev, &pos));
    ESP_LOGI(TAG, "Wiper after power-up: %d", pos);

    int dir = 1;
    while (1)
    {
        ESP_ERROR_CHECK(ds3502_set(&dev, pos, false));

        // 127 resistors between RH and RL, 10 kOhm end to end
        ESP_LOGI(TAG, "Wiper: %3d, R(W-RL): %0.2f kOhm", pos, 10.0 / DS3502_MAX * pos);

        if (pos >= DS3502_MAX)
            dir = -1;
        else if (pos == 0)
            dir = 1;
        pos += dir;

        vTaskDelay(pdMS_TO_TICKS(500));
    }
}

void app_main(void)
{
    ESP_ERROR_CHECK(i2cdev_init());

    xTaskCreate(demo, "demo", configMINIMAL_STACK_SIZE * 5, NULL, 5, NULL);
}
