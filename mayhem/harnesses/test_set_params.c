/* Known-answer test for the esp_rainmaker set-params path (run by mayhem/test.sh).
 * Each case delivers a set-params JSON on params/remote and compares the params report the node
 * publishes on params/local (all reports, newline-separated, exact string; "" = nothing must be published). Prints one
 * "ok <n>"/"not ok <n>" line per case and a final "passed=<P> failed=<F>". */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "shim.h"
#include "rmaker_fixture.h"
#include <esp_rmaker_cmd_resp.h>

/* Command-response cases: (role, command id, data) is TLV-encoded by rmaker_common's own
 * esp_rmaker_cmd_resp_test_send(), delivered on to-node, and the from-node response is compared as
 * text with non-printable bytes as \xHH. */
struct ccase { uint8_t role; uint16_t cmd; const char *data; const char *want; };
static const struct ccase ccases[] = {
#include "test_cmd_resp.cases"
};

/* User-mapping cases: a CmdSetUserMapping (user id, secret) packed with the component's own protobuf-c
 * code, sent to the cloud_user_assoc endpoint; compared: the handler's return code, the response
 * status/node id it packs, and the mapping JSON published on user/mapping. */
#include "esp_rmaker_user_mapping.pb-c.h"
struct ucase { const char *user, *secret; int want_rc; int want_status; const char *want_pub; };
static const struct ucase ucases[] = {
#include "test_user_mapping.cases"
};

static uint8_t tlv[256];
static size_t tlv_len;
static esp_err_t capture(const void *cmd, size_t len, void *priv)
{
    (void)priv;
    if (len > sizeof(tlv)) return ESP_FAIL;
    memcpy(tlv, cmd, len); tlv_len = len;
    return ESP_OK;
}

static void escape(char *out, size_t outsz, const char *in, size_t len)
{
    size_t o = 0;
    for (const unsigned char *c = (const unsigned char *)in; c < (const unsigned char *)in + len && o + 5 < outsz; c++) {
        if (*c >= 0x20 && *c < 0x7f && *c != '\\' && *c != '"') out[o++] = *c;
        else o += snprintf(out + o, outsz - o, "\\x%02x", *c);
    }
    out[o] = 0;
}

/* OTA job cases: a JSON payload delivered on otaurl; compared: the job the OTA callback received
 * (rmaker_ota_fixture_job()) and the status JSON published on otastatus, with the "ts" timestamp
 * replaced by T. */
#include "rmaker_ota_fixture.h"
struct ocase { const char *in; const char *want_job; const char *want_status; };
static const struct ocase ocases[] = {
#include "test_ota_url.cases"
};

/* Replace every "ts":<digits> by "ts":T (the status carries the wall-clock time). */
static void mask_ts(char *out, size_t outsz, const char *in)
{
    size_t o = 0;
    while (*in && o + 8 < outsz) {
        if (strncmp(in, "\"ts\":", 5) == 0) {
            memcpy(out + o, "\"ts\":T", 6); o += 6; in += 5;
            while (*in >= '0' && *in <= '9') in++;
        } else {
            out[o++] = *in++;
        }
    }
    out[o] = 0;
}

static void dump_str(const char *s)
{
    putchar('"');
    for (const unsigned char *c = (const unsigned char *)s; *c; c++) {
        if (*c == '"' || *c == '\\') printf("\\%c", *c);
        else if (*c == '\n') printf("\\n");
        else putchar(*c);
    }
    putchar('"');
}

struct tcase { const char *in; const char *want; };
static const struct tcase cases[] = {
#include "test_set_params.cases"
};

int main(int argc, char **argv)
{
    int dump = argc > 1 && strcmp(argv[1], "--dump") == 0;
    rmaker_fixture_init();
    int pass = 0, fail = 0;
    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); i++) {
        char *buf = strdup(cases[i].in);
        shim_mqtt_deliver("params/remote", buf, strlen(buf));
        free(buf);
        const char *got = shim_mqtt_published("params/local");
        if (!got) got = "";
        if (dump) { printf("{\""); for (const char *c = cases[i].in; *c; c++) printf(*c == '"' ? "\\\"" : "%c", *c); printf("\", \""); for (const char *c = got; *c; c++) printf(*c == '"' ? "\\\"" : *c == '\n' ? "\\n" : "%c", *c); printf("\"},\n"); }
        if (strcmp(got, cases[i].want) == 0) {
            pass++; printf("ok %zu\n", i);
        } else {
            fail++; printf("not ok %zu: input %s\n  want %s\n  got  %s\n", i, cases[i].in, cases[i].want, got);
        }
        rmaker_fixture_reset();
    }
    for (size_t i = 0; i < sizeof(ccases) / sizeof(ccases[0]); i++) {
        tlv_len = 0;
        esp_rmaker_cmd_resp_test_send("req-1", ccases[i].role, ccases[i].cmd, ccases[i].data,
                ccases[i].data ? strlen(ccases[i].data) : 0, capture, NULL);
        shim_mqtt_deliver("to-node", tlv, tlv_len);
        /* Responses are binary TLV: compare them hex-escaped. */
        size_t glen;
        const char *got = shim_mqtt_published_bytes("from-node", &glen);
        static char esc[4096];
        escape(esc, sizeof(esc), got ? got : "", glen);
        if (dump) {
            static char din[1024];
            escape(din, sizeof(din), ccases[i].data, strlen(ccases[i].data));
            printf("{%u, %u, \"%s\", \"%s\"},\n", ccases[i].role, ccases[i].cmd, din, esc);
        }
        if (strcmp(esc, ccases[i].want) == 0) {
            pass++; printf("ok cmd %zu\n", i);
        } else {
            fail++; printf("not ok cmd %zu\n  want %s\n  got  %s\n", i, ccases[i].want, esc);
        }
        rmaker_fixture_reset();
    }
    for (size_t i = 0; i < sizeof(ucases) / sizeof(ucases[0]); i++) {
        Rainmaker__RMakerConfigPayload req = RAINMAKER__RMAKER_CONFIG_PAYLOAD__INIT;
        Rainmaker__CmdSetUserMapping cmd = RAINMAKER__CMD_SET_USER_MAPPING__INIT;
        cmd.userid = (char *)ucases[i].user;
        cmd.secretkey = (char *)ucases[i].secret;
        req.msg = RAINMAKER__RMAKER_CONFIG_MSG_TYPE__TypeCmdSetUserMapping;
        req.payload_case = RAINMAKER__RMAKER_CONFIG_PAYLOAD__PAYLOAD_CMD_SET_USER_MAPPING;
        req.cmd_set_user_mapping = &cmd;
        size_t n = rainmaker__rmaker_config_payload__get_packed_size(&req);
        uint8_t *in = malloc(n ? n : 1);
        rainmaker__rmaker_config_payload__pack(&req, in);
        uint8_t *out = NULL; ssize_t outlen = 0;
        int rc = shim_endpoint_call("cloud_user_assoc", in, (ssize_t)n, &out, &outlen);
        int status = -1;
        if (out) {
            Rainmaker__RMakerConfigPayload *resp = rainmaker__rmaker_config_payload__unpack(NULL, outlen, out);
            if (resp && resp->resp_set_user_mapping) status = resp->resp_set_user_mapping->status;
            if (resp) rainmaker__rmaker_config_payload__free_unpacked(resp, NULL);
        }
        free(out); free(in);
        const char *pub = shim_mqtt_published("user/mapping");
        if (!pub) pub = "";
        if (dump) printf("U\t%s\t%s\t%d\t%d\t%s\n", ucases[i].user, ucases[i].secret, rc, status, pub);
        if (rc == ucases[i].want_rc && status == ucases[i].want_status && strcmp(pub, ucases[i].want_pub) == 0) {
            pass++; printf("ok um %zu\n", i);
        } else {
            fail++; printf("not ok um %zu: rc %d status %d pub %s\n", i, rc, status, pub);
        }
        rmaker_fixture_reset();
    }
    rmaker_ota_fixture_init();
    for (size_t i = 0; i < sizeof(ocases) / sizeof(ocases[0]); i++) {
        char *buf = strdup(ocases[i].in);
        shim_mqtt_deliver("otaurl", buf, strlen(buf));
        free(buf);
        const char *pub = shim_mqtt_published("otastatus");
        static char status[4096];
        mask_ts(status, sizeof(status), pub ? pub : "");
        const char *got_job = rmaker_ota_fixture_job();
        if (dump) { printf("{"); dump_str(ocases[i].in); printf(", "); dump_str(got_job); printf(", "); dump_str(status); printf("},\n"); }
        if (strcmp(got_job, ocases[i].want_job) == 0 && strcmp(status, ocases[i].want_status) == 0) {
            pass++; printf("ok ota %zu\n", i);
        } else {
            fail++; printf("not ok ota %zu: input %s\n  job %s\n  status %s\n", i, ocases[i].in, got_job, status);
        }
        rmaker_ota_fixture_reset();
    }
    printf("passed=%d failed=%d\n", pass, fail);
    return fail ? 1 : 0;
}
