/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "reset_button.h"
#include "ws2812_led.h"
#include "nvs_storage.h"
#include "esp_log.h"
#include "driver/gpio.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

static const char *TAG = "RESET_BUTTON";
static TaskHandle_t s_button_task = NULL;

static void button_detect_task(void *pvParameters)
{
    // 配置 BOOT 按钮 GPIO
    gpio_config_t io_conf = {
        .pin_bit_mask = (1ULL << BOOT_BUTTON_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    gpio_config(&io_conf);
    
    ESP_LOGI(TAG, "按键检测任务已启动 (GPIO%d)", BOOT_BUTTON_GPIO);
    
    uint32_t press_start_time = 0;
    bool is_pressed = false;
    bool led_started = false;
    
    while (1) {
        int button_level = gpio_get_level(BOOT_BUTTON_GPIO);
        
        if (button_level == 0) {
            if (!is_pressed) {
                is_pressed = true;
                press_start_time = esp_timer_get_time() / 1000;
                ESP_LOGI(TAG, "按钮按下");
            } else {
                uint32_t press_duration = (esp_timer_get_time() / 1000) - press_start_time;
                
                // 检查是否达到闪烁时间（1 秒）
                if (press_duration >= LED_BLINK_START_MS && !led_started) {
                    ws2812_start_blink(LED_BRIGHTNESS, 0, 0);
                    led_started = true;
                    ESP_LOGI(TAG, "长按 %d 秒，LED 开始闪烁，继续长按 %d 秒擦除", 
                             LED_BLINK_START_MS / 1000, LED_BLINK_DURATION / 1000);
                }
                
                // 检查是否达到擦除时间（1 秒 + 4 秒 = 5 秒）
                if (press_duration >= (LED_BLINK_START_MS + LED_BLINK_DURATION) && led_started) {
                    ESP_LOGI(TAG, "长按确认，正在擦除 NVS...");
                    
                    esp_err_t err = nvs_flash_erase();
                    if (err == ESP_OK) {
                        ESP_LOGI(TAG, "NVS 擦除成功，即将重启...");
                        vTaskDelay(pdMS_TO_TICKS(500));
                        esp_restart();
                    } else {
                        ESP_LOGE(TAG, "NVS 擦除失败：%s", esp_err_to_name(err));
                    }
                    
                    ws2812_stop_blink();
                    is_pressed = false;
                    led_started = false;
                }
            }
        } else {
            if (is_pressed) {
                uint32_t press_duration = (esp_timer_get_time() / 1000) - press_start_time;
                ESP_LOGI(TAG, "按钮释放，按下时长：%d ms", press_duration);
                
                // 如果已达到闪烁时间但松开了，关闭 LED
                if (press_duration >= LED_BLINK_START_MS && led_started) {
                    ESP_LOGI(TAG, "松开按钮，取消重置并关闭 LED");
                    ws2812_stop_blink();
                    led_started = false;
                }
                
                is_pressed = false;
                led_started = false;
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(50));
    }
}

esp_err_t reset_button_init(void)
{
    ESP_LOGI(TAG, "重置按钮初始化完成");
    return ESP_OK;
}

esp_err_t reset_button_start_task(void)
{
    if (s_button_task != NULL) {
        ESP_LOGW(TAG, "按钮任务已启动");
        return ESP_ERR_INVALID_STATE;
    }
    
    BaseType_t ret = xTaskCreate(button_detect_task, "button_detect", 4096, NULL, 5, &s_button_task);
    if (ret != pdPASS) {
        ESP_LOGE(TAG, "创建按钮任务失败");
        return ESP_ERR_NO_MEM;
    }
    
    ESP_LOGI(TAG, "重置按钮任务已启动 (长按 1 秒红灯闪，5 秒擦除)");
    return ESP_OK;
}
