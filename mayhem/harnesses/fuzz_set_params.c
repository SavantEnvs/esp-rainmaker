/* Fuzz target: an MQTT "params/remote" (set-params) message from the cloud, delivered to the
 * callback esp_rmaker_params_mqtt_init() subscribed, i.e. esp_rmaker_handle_set_params() ->
 * per-device JSON param extraction, bounds/valid-list checks, write callbacks and the report JSON. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "shim.h"
#include "rmaker_fixture.h"

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    rmaker_fixture_init();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    /* MQTT payloads are byte buffers the component may tokenize in place: give it a private copy. */
    char *buf = malloc(size ? size : 1);
    if (!buf) return 0;
    memcpy(buf, data, size);
    shim_mqtt_deliver("params/remote", buf, size);
    free(buf);
    rmaker_fixture_reset();
    return 0;
}
