/* OTA-using-topics fixture: a RainMaker OTA handle of type OTA_USING_TOPICS, enabled the way
 * esp_rmaker_ota_enable() does it (esp_rmaker_ota_enable_using_topics) and started by the
 * RMAKER_EVENT_STARTED event, so esp_rmaker_ota_using_topics.c subscribes its own "otaurl" handler on
 * the shim's MQTT transport. Inputs are then delivered on that topic.
 *
 * esp_rmaker_ota.c (the HTTPS/flash download stage) is not built: it needs esp_https_ota, partitions
 * and Wi-Fi. The three functions below stand in for it, with the same logic minus the download:
 * esp_rmaker_ota_common_cb() hands the parsed job to ota_cb, which records it instead of fetching. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <esp_rmaker_core.h>
#include <esp_rmaker_ota.h>
#include "esp_rmaker_ota_internal.h"
#include "shim.h"
#include "rmaker_ota_fixture.h"

static esp_rmaker_ota_t *ota;
static char job[4096];

/* As esp_rmaker_ota.c. */
char *esp_rmaker_ota_status_to_string(ota_status_t status)
{
    switch (status) {
        case OTA_STATUS_IN_PROGRESS: return "in-progress";
        case OTA_STATUS_SUCCESS: return "success";
        case OTA_STATUS_FAILED: return "failed";
        case OTA_STATUS_DELAYED: return "delayed";
        case OTA_STATUS_REJECTED: return "rejected";
        default: return "invalid";
    }
}

/* As esp_rmaker_ota.c, for OTA_USING_TOPICS (no event is posted: the shim has no event loop). */
esp_err_t esp_rmaker_ota_report_status(esp_rmaker_ota_handle_t ota_handle, ota_status_t status, char *additional_info)
{
    if (!ota_handle) return ESP_FAIL;
    esp_rmaker_ota_t *o = (esp_rmaker_ota_t *)ota_handle;
    esp_err_t err = esp_rmaker_ota_report_status_using_topics(ota_handle, status, additional_info);
    if (err == ESP_OK) o->last_reported_status = status;
    return err;
}

/* As esp_rmaker_ota.c: build esp_rmaker_ota_data_t from the parsed job, call ota_cb, finish. */
void esp_rmaker_ota_common_cb(void *priv)
{
    if (!priv) return;
    esp_rmaker_ota_t *o = (esp_rmaker_ota_t *)priv;
    if (o->url) {
        esp_rmaker_ota_data_t ota_data = {
            .url = o->url,
            .filesize = o->filesize,
            .fw_version = o->fw_version,
            .file_md5 = o->file_md5,
            .ota_job_id = (char *)o->transient_priv,
            .server_cert = o->server_cert,
            .priv = o->priv,
            .metadata = o->metadata,
        };
        o->ota_cb((esp_rmaker_ota_handle_t)o, &ota_data);
    }
    esp_rmaker_ota_finish_using_topics(o);
}

/* The application's OTA callback: record the job it was given (instead of downloading it) and report
 * it in progress, as esp_rmaker_ota_default_cb does before the download. */
static esp_err_t record_cb(esp_rmaker_ota_handle_t h, esp_rmaker_ota_data_t *d)
{
    snprintf(job, sizeof(job), "url=%s job=%s fw=%s md5=%s size=%d meta=%s", d->url,
            d->ota_job_id ? d->ota_job_id : "(null)", d->fw_version ? d->fw_version : "(null)",
            d->file_md5 ? d->file_md5 : "(null)", d->filesize, d->metadata ? d->metadata : "(null)");
    esp_rmaker_ota_report_status(h, OTA_STATUS_IN_PROGRESS, "Starting OTA Upgrade");
    return ESP_OK;
}

void rmaker_ota_fixture_init(void)
{
    ota = calloc(1, sizeof(*ota));
    if (!ota) abort();
    ota->type = OTA_USING_TOPICS;
    ota->ota_cb = record_cb;
    if (esp_rmaker_ota_enable_using_topics(ota) != ESP_OK) abort();
    /* esp_rmaker_start(): node config published, RMAKER_EVENT_STARTED posted -> the OTA work function
     * subscribes the otaurl topic. */
    shim_event_fire(RMAKER_EVENT, RMAKER_EVENT_STARTED, NULL);
    rmaker_ota_fixture_reset();
}

const char *rmaker_ota_fixture_job(void)
{
    return job;
}

void rmaker_ota_fixture_reset(void)
{
    /* Every path of the otaurl handler ends in esp_rmaker_ota_finish_using_topics(), which frees the job
     * and clears ota_in_progress; abort if that ever stops holding, so no state leaks between inputs. */
    if (ota->ota_in_progress || ota->url || ota->fw_version || ota->file_md5 || ota->metadata || ota->transient_priv)
        abort();
    ota->last_reported_status = 0;
    job[0] = 0;
    shim_mqtt_reset_published();
}
