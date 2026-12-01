/* Fuzz target: the "Schedules" array of a set-params message for the schedule service (esp_rmaker_schedule.c: add/edit/remove/enable ops, triggers incl. daylight, validity, action JSON) and esp_schedule.
 * The input is the array value; the harness wraps it as {"Schedule":{"Schedules":<input>}} and delivers it on
 * params/remote exactly like fuzz_set_params, so the service's own write callback parses it. */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "shim.h"
#include "rmaker_fixture.h"

static const char prefix[] = "{\"Schedule\":{\"Schedules\":";
static const char suffix[] = "}}";

int LLVMFuzzerInitialize(int *argc, char ***argv)
{
    (void)argc; (void)argv;
    rmaker_fixture_init();
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
    size_t len = sizeof(prefix) - 1 + size + sizeof(suffix) - 1;
    char *buf = malloc(len);
    if (!buf) return 0;
    memcpy(buf, prefix, sizeof(prefix) - 1);
    memcpy(buf + sizeof(prefix) - 1, data, size);
    memcpy(buf + sizeof(prefix) - 1 + size, suffix, sizeof(suffix) - 1);
    shim_mqtt_deliver("params/remote", buf, len);
    free(buf);
    rmaker_fixture_reset();
    return 0;
}
