/* Fuzz target: an MQTT "to-node" command message (TLV: request id, user role, command id, data),
 * delivered to the callback esp_rmaker_cmd_response_enable() subscribed -> rmaker_common's
 * esp_rmaker_cmd_response_handler() TLV parser -> registered command handlers, incl. the set-params
 * command (id 1, esp_rmaker_param_cmd_resp.c) and its JSON response. */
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

/* Precondition from rmaker_common's TLV walker (components/rmaker_cmd_resp/src/cmd_resp.c,
 * esp_rmaker_get_value_from_tlv lines 123-144 and its twin esp_rmaker_get_tlv_length lines 84-103):
 * it loops `while (buflen > 0)` and at every element boundary reads the 2-byte TLV header, type
 * buf[curlen] and length buf[curlen + 1] (lines 124-125 and 143-144), so it assumes that at least 2
 * bytes (a whole header) remain at each boundary. When exactly 1 byte remains it reads 1 byte past the
 * payload: a known upstream heap-buffer-overflow READ (reproducer: mayhem/cmd-resp/known/
 * tlv-overread-1byte, crashed by mayhem/out/fuzz_cmd_resp-unguarded-standalone). The walk is the same
 * for every TLV type it looks for, so this skips exactly the inputs whose header chain, walked from
 * offset 0 the way cmd_resp.c walks it, ends on a 1-byte remainder. Everything else (including chains
 * that overshoot the end, which the walker handles) reaches the fully sanitized parser.
 * Build with -DRMAKER_NO_TLV_GUARD to drop the guard (the -unguarded reproducer does). */
static int tlv_chain_ends_in_half_header(const uint8_t *buf, size_t size)
{
    size_t off = 0;
    while (off < size) {
        if (size - off == 1) {
            return 1;
        }
        off += 2 + (size_t)buf[off + 1];
    }
    return 0;
}

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
#ifndef RMAKER_NO_TLV_GUARD
    if (tlv_chain_ends_in_half_header(data, size)) {
        return -1;
    }
#endif
    uint8_t *buf = malloc(size ? size : 1);
    if (!buf) return 0;
    memcpy(buf, data, size);
    shim_mqtt_deliver("to-node", buf, size);
    free(buf);
    rmaker_fixture_reset();
    return 0;
}
