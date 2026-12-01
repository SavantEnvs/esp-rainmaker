/* Fuzz target: the OTA job JSON the cloud sends on node/<id>/otaurl, parsed by ota_url_handler()
 * (esp_rmaker_ota_using_topics.c: ota_job_id, url, file_md5, file_size, fw_version, metadata) and
 * handed through esp_rmaker_ota_common_cb to the application's OTA callback; failures are reported on
 * otastatus. The input is the MQTT payload, delivered to the handler the component subscribed. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "shim.h"
#include "rmaker_ota_fixture.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    rmaker_ota_fixture_init();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    char *buf = malloc(size ? size : 1);
    if (!buf) return 0;
    memcpy(buf, data, size);
    shim_mqtt_deliver("otaurl", buf, size);
    free(buf);
    rmaker_ota_fixture_reset();
    return 0;
}
