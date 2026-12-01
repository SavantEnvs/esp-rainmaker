/* Host shim: logging compiled out (arguments still type-checked). */
#pragma once
#include <stdio.h>
static inline void __esp_log_nop(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
static inline void __esp_log_nop(const char *fmt, ...) { (void)fmt; }
#define ESP_LOGE(tag, fmt, ...) __esp_log_nop(fmt, ##__VA_ARGS__)
#define ESP_LOGW(tag, fmt, ...) __esp_log_nop(fmt, ##__VA_ARGS__)
#define ESP_LOGI(tag, fmt, ...) __esp_log_nop(fmt, ##__VA_ARGS__)
#define ESP_LOGD(tag, fmt, ...) __esp_log_nop(fmt, ##__VA_ARGS__)
#define ESP_LOGV(tag, fmt, ...) __esp_log_nop(fmt, ##__VA_ARGS__)
#define ESP_LOG_BUFFER_HEX(tag, b, l) do { (void)(b); (void)(l); } while (0)
#define ESP_LOG_BUFFER_HEXDUMP(tag, b, l, lvl) do { (void)(b); (void)(l); } while (0)
