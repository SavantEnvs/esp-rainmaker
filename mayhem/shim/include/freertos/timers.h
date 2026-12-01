/* Host shim of FreeRTOS software timers: timers are created but never fire (the fuzz run has no
 * scheduler); schedules are parsed, stored and reported, not triggered. */
#pragma once
#include <freertos/FreeRTOS.h>
TimerHandle_t xTimerCreate(const char *name, TickType_t period, UBaseType_t reload, void *id, TimerCallbackFunction_t cb);
BaseType_t xTimerStart(TimerHandle_t t, TickType_t wait);
BaseType_t xTimerStop(TimerHandle_t t, TickType_t wait);
BaseType_t xTimerDelete(TimerHandle_t t, TickType_t wait);
BaseType_t xTimerChangePeriod(TimerHandle_t t, TickType_t period, TickType_t wait);
BaseType_t xTimerReset(TimerHandle_t t, TickType_t wait);
void *pvTimerGetTimerID(TimerHandle_t t);
