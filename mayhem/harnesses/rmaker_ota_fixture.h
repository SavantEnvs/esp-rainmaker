#pragma once
/* Enable OTA using topics and subscribe its otaurl handler on the shim's MQTT transport. */
void rmaker_ota_fixture_init(void);
/* Clear the recorded job and publishes after an input. */
void rmaker_ota_fixture_reset(void);
/* "url=.. job=.. fw=.. md5=.. size=.. meta=.." for the job the last input handed to the OTA callback, or "". */
const char *rmaker_ota_fixture_job(void);
