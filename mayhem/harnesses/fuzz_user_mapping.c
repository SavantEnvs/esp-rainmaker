/* Fuzz target: a protocomm message on the "cloud_user_assoc" provisioning endpoint (phone -> device
 * over BLE/SoftAP during provisioning): the handler esp_rmaker_user_mapping_endpoint_register()
 * registers unpacks the RMakerConfigPayload protobuf, starts user-node mapping (user id / secret)
 * and packs the response; the mapping request is then published as JSON. */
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
    uint8_t *in = malloc(size ? size : 1);
    if (!in) return 0;
    memcpy(in, data, size);
    uint8_t *out = NULL;
    ssize_t outlen = 0;
    shim_endpoint_call("cloud_user_assoc", in, (ssize_t)size, &out, &outlen);
    free(out);
    free(in);
    rmaker_fixture_reset();
    return 0;
}
