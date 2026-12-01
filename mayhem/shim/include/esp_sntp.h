/* Host shim: SNTP reported as already running, so esp_schedule never starts it. */
#pragma once
#include <stdbool.h>
#define SNTP_OPMODE_POLL 0
static inline bool esp_sntp_enabled(void) { return true; }
static inline void esp_sntp_setoperatingmode(int m) { (void)m; }
static inline void esp_sntp_setservername(int i, const char *s) { (void)i; (void)s; }
static inline void esp_sntp_init(void) {}
