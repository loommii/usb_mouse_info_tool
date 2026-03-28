/*
 * SPDX-FileCopyrightText: 2024-2026 USB Mouse Info Tool
 *
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "ws2812_led.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "led_strip.h"
#include "driver/gpio.h"

static const char *TAG = "WS2812_LED";
static led_strip_handle_t s_led_strip = NULL;
static TaskHandle_t s_blink_task = NULL;
static bool s_blink_running = false;

// 闪烁任务
static void blink_task_func(void *arg)
{
    uint8_t *colors = (uint8_t*)arg;
    uint8_t r = colors[0], g = colors[1], b = colors[2];
    free(colors);
    
    while (s_blink_running) {
        ws2812_set_color(r, g, b);
        vTaskDelay(pdMS_TO_TICKS(LED_BLINK_INTERVAL));
        ws2812_off();
        vTaskDelay(pdMS_TO_TICKS(LED_BLINK_INTERVAL));
    }
    
    ws2812_off();
    vTaskDelete(NULL);
}

esp_err_t ws2812_led_init(void)
{
    if (s_led_strip != NULL) {
        ESP_LOGW(TAG, "LED 已初始化");
        return ESP_ERR_INVALID_STATE;
    }
    
    led_strip_config_t strip_config = {
        .strip_gpio_num = WS2812_GPIO,
        .max_leds = 1,
        .led_model = LED_MODEL_WS2812,
        .color_component_format = LED_STRIP_COLOR_COMPONENT_FMT_GRB,
        .flags = {.invert_out = false}
    };
    
    led_strip_rmt_config_t rmt_config = {
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 10 * 1000 * 1000,
        .mem_block_symbols = 64,
        .flags = {.with_dma = false}
    };
    
    esp_err_t ret = led_strip_new_rmt_device(&strip_config, &rmt_config, &s_led_strip);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "创建 LED 灯条失败：%s", esp_err_to_name(ret));
        return ret;
    }
    
    ws2812_off();
    ESP_LOGI(TAG, "WS2812 初始化完成 (GPIO%d)", WS2812_GPIO);
    return ESP_OK;
}

esp_err_t ws2812_set_color(uint8_t r, uint8_t g, uint8_t b)
{
    if (s_led_strip == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    
    led_strip_set_pixel(s_led_strip, 0, r, g, b);
    return led_strip_refresh(s_led_strip);
}

esp_err_t ws2812_off(void)
{
    if (s_led_strip == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    
    return led_strip_clear(s_led_strip);
}

esp_err_t ws2812_start_blink(uint8_t r, uint8_t g, uint8_t b)
{
    if (s_blink_running) {
        ws2812_stop_blink();
    }
    
    s_blink_running = true;
    
    uint8_t *colors = (uint8_t*)malloc(3);
    if (colors == NULL) {
        return ESP_ERR_NO_MEM;
    }
    colors[0] = r;
    colors[1] = g;
    colors[2] = b;
    
    BaseType_t ret = xTaskCreate(blink_task_func, "led_blink", 2048, colors, 5, &s_blink_task);
    if (ret != pdPASS) {
        free(colors);
        ESP_LOGE(TAG, "创建闪烁任务失败");
        return ESP_ERR_NO_MEM;
    }
    
    ESP_LOGI(TAG, "LED 闪烁任务已启动");
    return ESP_OK;
}

esp_err_t ws2812_stop_blink(void)
{
    if (!s_blink_running || s_blink_task == NULL) {
        return ESP_OK;
    }
    
    s_blink_running = false;
    
    // 等待任务自行退出
    vTaskDelay(pdMS_TO_TICKS(LED_BLINK_INTERVAL * 3));
    s_blink_task = NULL;
    
    ESP_LOGI(TAG, "LED 闪烁任务已停止");
    return ESP_OK;
}
