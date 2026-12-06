/*
 * The MIT License (MIT)
 *
 * Copyright (c) 2021 Ruslan V. Uss <unclerus@gmail.com>
 *
 * Permission is hereby granted, free of charge, to any person obtaining a copy
 * of this software and associated documentation files (the "Software"), to deal
 * in the Software without restriction, including without limitation the rights
 * to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 * copies of the Software, and to permit persons to whom the Software is
 * furnished to do so, subject to the following conditions:
 * The above copyright notice and this permission notice shall be included in all
 * copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 * AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 * LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

/**
 * @file ds3502.c
 *
 * ESP-IDF driver for nonvolatile digital potentiometer DS3502
 *
 * Copyright (c) 2021 Ruslan V. Uss <unclerus@gmail.com>
 *
 * MIT Licensed as described in the file LICENSE
 */

#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>
#include "ds3502.h"

static const char *TAG = "ds3502";

#define I2C_FREQ_HZ 400000 // the datasheet limit of the chip

#define REG_WR_IVR 0x00
#define REG_CR     0x02

// The MODE bit of the control register selects what a write to 00h touches:
// 1 - the wiper register only, 0 - both the wiper register and the EEPROM.
// The control register powers up as 00h, that is MODE = 0.
#define CR_MODE_WR_ONLY 0x80
#define CR_MODE_WR_IVR  0x00

// The EEPROM cycle starts at the STOP condition and takes 20 ms at most, and
// the chip does not acknowledge its address while the cycle is in progress.
#define EEPROM_WRITE_MS 25

#define CHECK_ARG(VAL) do { if (!(VAL)) return ESP_ERR_INVALID_ARG; } while (0)

esp_err_t ds3502_init_desc(i2c_dev_t *dev, uint8_t addr, i2c_port_t port, gpio_num_t sda_gpio, gpio_num_t scl_gpio)
{
    CHECK_ARG(dev && addr >= DS3502_ADDR_0 && addr <= DS3502_ADDR_3);

    dev->port = port;
    dev->addr = addr;
    dev->cfg.sda_io_num = sda_gpio;
    dev->cfg.scl_io_num = scl_gpio;
    dev->cfg.master.clk_speed = I2C_FREQ_HZ;

    return i2c_dev_create_mutex(dev);
}

esp_err_t ds3502_free_desc(i2c_dev_t *dev)
{
    CHECK_ARG(dev);

    return i2c_dev_delete_mutex(dev);
}

esp_err_t ds3502_init(i2c_dev_t *dev)
{
    CHECK_ARG(dev);

    // The chip powers up in MODE = 0, where a write to 00h goes to the EEPROM
    // as well. Switch it to MODE = 1, so ds3502_set() without saving stays in
    // the SRAM and does not wear the EEPROM out.
    uint8_t mode = CR_MODE_WR_ONLY;
    I2C_DEV_TAKE_MUTEX(dev);
    I2C_DEV_CHECK(dev, i2c_dev_write_reg(dev, REG_CR, &mode, 1));
    I2C_DEV_GIVE_MUTEX(dev);

    return ESP_OK;
}

esp_err_t ds3502_get(i2c_dev_t *dev, uint8_t *pos)
{
    CHECK_ARG(dev && pos);

    I2C_DEV_TAKE_MUTEX(dev);
    I2C_DEV_CHECK(dev, i2c_dev_read_reg(dev, REG_WR_IVR, pos, 1));
    I2C_DEV_GIVE_MUTEX(dev);

    return ESP_OK;
}

esp_err_t ds3502_set(i2c_dev_t *dev, uint8_t pos, bool save)
{
    CHECK_ARG(dev && pos <= DS3502_MAX);

    esp_err_t err = ESP_OK;

    I2C_DEV_TAKE_MUTEX(dev);
    if (save)
    {
        // MODE = 0 makes the following write update the EEPROM too
        uint8_t mode = CR_MODE_WR_IVR;
        err = i2c_dev_write_reg(dev, REG_CR, &mode, 1);
        if (err)
            goto quit;
    }

    err = i2c_dev_write_reg(dev, REG_WR_IVR, &pos, 1);

    if (save)
    {
        if (!err)
            vTaskDelay(pdMS_TO_TICKS(EEPROM_WRITE_MS));

        // Return to the SRAM-only mode even when the write failed: leaving the
        // chip in MODE = 0 would make the next ds3502_set() without saving
        // write the EEPROM on every call.
        uint8_t mode = CR_MODE_WR_ONLY;
        esp_err_t restore = i2c_dev_write_reg(dev, REG_CR, &mode, 1);
        if (restore)
            ESP_LOGE(TAG, "Could not restore the SRAM-only mode: %s", esp_err_to_name(restore));
        if (!err)
            err = restore;
    }

quit:
    I2C_DEV_GIVE_MUTEX(dev);

    return err;
}
