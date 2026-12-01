#pragma once
#include <esp_rmaker_core.h>
/* Build the fuzz node once (devices with every parameter value type, bounds, valid-string lists,
 * a per-param write callback and a bulk write callback, like a real RainMaker app), subscribe the
 * params topic through the fake MQTT transport. */
void rmaker_fixture_init(void);
/* Restore every parameter to its initial value and clear the recorded publishes, so each input
 * starts from the same node state. */
void rmaker_fixture_reset(void);
