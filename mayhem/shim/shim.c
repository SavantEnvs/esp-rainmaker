/* Host environment shim for esp_rainmaker (see shim.h). Mocks the transport and platform only;
 * all RainMaker parsing/handling code is the real upstream source. */
#include <stdlib.h>
#include <string.h>
#include <esp_err.h>
#include <esp_event.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs.h>
#include <esp_app_desc.h>
#include <esp_rmaker_mqtt.h>
#include <esp_rmaker_utils.h>
#include "shim.h"

#define MAX_SUBS 32
#define MAX_PUBS 32
static struct { char *topic; esp_rmaker_mqtt_subscribe_cb_t cb; void *priv; } subs[MAX_SUBS];
static struct { char *topic; char *data; size_t len; } pubs[MAX_PUBS];
static const esp_rmaker_node_t *shim_node;

static int ends_with(const char *s, const char *suffix)
{
    size_t a = strlen(s), b = strlen(suffix);
    return a >= b && strcmp(s + a - b, suffix) == 0;
}

void shim_set_node(const esp_rmaker_node_t *node) { shim_node = node; }
const esp_rmaker_node_t *esp_rmaker_get_node(void) { return shim_node; }
char *esp_rmaker_get_node_id(void) { return "fuzznode0001"; }
bool esp_rmaker_is_local_only(void) { return false; }

esp_err_t esp_rmaker_mqtt_subscribe(const char *topic, esp_rmaker_mqtt_subscribe_cb_t cb, uint8_t qos, void *priv)
{
    (void)qos;
    for (int i = 0; i < MAX_SUBS; i++) {
        if (subs[i].topic && strcmp(subs[i].topic, topic) == 0) {
            subs[i].cb = cb; subs[i].priv = priv; return ESP_OK;
        }
    }
    for (int i = 0; i < MAX_SUBS; i++) {
        if (!subs[i].topic) {
            subs[i].topic = strdup(topic); subs[i].cb = cb; subs[i].priv = priv; return ESP_OK;
        }
    }
    return ESP_ERR_NO_MEM;
}

esp_err_t esp_rmaker_mqtt_unsubscribe(const char *topic)
{
    for (int i = 0; i < MAX_SUBS; i++) {
        if (subs[i].topic && strcmp(subs[i].topic, topic) == 0) {
            free(subs[i].topic); subs[i].topic = NULL; subs[i].cb = NULL;
        }
    }
    return ESP_OK;
}

int shim_mqtt_deliver(const char *suffix, void *payload, size_t len)
{
    for (int i = 0; i < MAX_SUBS; i++) {
        if (subs[i].topic && ends_with(subs[i].topic, suffix)) {
            subs[i].cb(subs[i].topic, payload, len, subs[i].priv);
            return 0;
        }
    }
    return -1;
}

esp_err_t esp_rmaker_mqtt_publish(const char *topic, void *data, size_t len, uint8_t qos, int *msg_id)
{
    (void)qos;
    if (msg_id) *msg_id = 1;
    int slot = -1;
    for (int i = 0; i < MAX_PUBS; i++) {
        if (pubs[i].topic && strcmp(pubs[i].topic, topic) == 0) { slot = i; break; }
        if (!pubs[i].topic && slot < 0) slot = i;
    }
    if (slot < 0) return ESP_OK;
    if (!pubs[slot].topic) pubs[slot].topic = strdup(topic);
    /* Append, newline-separated, so every publish since the last reset is visible. */
    size_t old = pubs[slot].data ? pubs[slot].len : 0;
    char *n = realloc(pubs[slot].data, old + len + 2);
    if (!n) return ESP_ERR_NO_MEM;
    if (old) n[old++] = '\n';
    memcpy(n + old, data, len);
    n[old + len] = '\0';
    pubs[slot].data = n;
    pubs[slot].len = old + len;
    return ESP_OK;
}

const char *shim_mqtt_published_bytes(const char *suffix, size_t *len)
{
    for (int i = 0; i < MAX_PUBS; i++) {
        if (pubs[i].topic && ends_with(pubs[i].topic, suffix)) {
            if (len) *len = pubs[i].len;
            return pubs[i].data;
        }
    }
    if (len) *len = 0;
    return NULL;
}

const char *shim_mqtt_published(const char *suffix) { return shim_mqtt_published_bytes(suffix, NULL); }

void shim_mqtt_reset_published(void)
{
    for (int i = 0; i < MAX_PUBS; i++) {
        free(pubs[i].topic); free(pubs[i].data); pubs[i].topic = pubs[i].data = NULL; pubs[i].len = 0;
    }
}

void esp_rmaker_create_mqtt_topic(char *buf, size_t size, const char *suffix, const char *rule)
{
    (void)rule;
    snprintf(buf, size, "node/%s/%s", esp_rmaker_get_node_id(), suffix);
}
bool esp_rmaker_mqtt_is_budget_available(void) { return true; }
bool esp_rmaker_is_mqtt_connected(void) { return true; }
/* esp_rmaker_core.c: no network id is configured (it is set only by the network provisioning flow). */
char *esp_rmaker_get_network_id(void) { return NULL; }

/* NVS: no persistent storage on the host; every access reports "not found". */
esp_err_t nvs_open(const char *ns, nvs_open_mode_t m, nvs_handle_t *h) { (void)ns; (void)m; (void)h; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_open_from_partition(const char *p, const char *ns, nvs_open_mode_t m, nvs_handle_t *h) { (void)p; return nvs_open(ns, m, h); }
void nvs_close(nvs_handle_t h) { (void)h; }
esp_err_t nvs_commit(nvs_handle_t h) { (void)h; return ESP_OK; }
esp_err_t nvs_erase_key(nvs_handle_t h, const char *k) { (void)h; (void)k; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_get_blob(nvs_handle_t h, const char *k, void *v, size_t *l) { (void)h; (void)k; (void)v; (void)l; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_set_blob(nvs_handle_t h, const char *k, const void *v, size_t l) { (void)h; (void)k; (void)v; (void)l; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_get_str(nvs_handle_t h, const char *k, char *v, size_t *l) { (void)h; (void)k; (void)v; (void)l; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_set_str(nvs_handle_t h, const char *k, const char *v) { (void)h; (void)k; (void)v; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_get_u8(nvs_handle_t h, const char *k, uint8_t *v) { (void)h; (void)k; (void)v; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_set_u8(nvs_handle_t h, const char *k, uint8_t v) { (void)h; (void)k; (void)v; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_get_i32(nvs_handle_t h, const char *k, int32_t *v) { (void)h; (void)k; (void)v; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_set_i32(nvs_handle_t h, const char *k, int32_t v) { (void)h; (void)k; (void)v; return ESP_ERR_NVS_NOT_FOUND; }

static const esp_app_desc_t app_desc = { .version = "1.0.0", .project_name = "fuzz" };
const esp_app_desc_t *esp_app_get_description(void) { return &app_desc; }

esp_err_t esp_event_post(esp_event_base_t b, int32_t id, const void *d, size_t s, uint32_t t) { (void)b; (void)id; (void)d; (void)s; (void)t; return ESP_OK; }
/* Registered handlers are recorded, never called by esp_event_post(); only shim_event_fire() (used by a
 * fixture to play an event such as RMAKER_EVENT_STARTED) dispatches to them. */
static struct { esp_event_base_t base; int32_t id; esp_event_handler_t h; void *arg; } handlers[32];
esp_err_t esp_event_handler_register(esp_event_base_t b, int32_t id, esp_event_handler_t h, void *a)
{
    for (size_t i = 0; i < sizeof(handlers) / sizeof(handlers[0]); i++) {
        if (!handlers[i].h) {
            handlers[i].base = b; handlers[i].id = id; handlers[i].h = h; handlers[i].arg = a;
            return ESP_OK;
        }
    }
    return ESP_ERR_NO_MEM;
}
esp_err_t esp_event_handler_unregister(esp_event_base_t b, int32_t id, esp_event_handler_t h)
{
    for (size_t i = 0; i < sizeof(handlers) / sizeof(handlers[0]); i++) {
        if (handlers[i].h == h && handlers[i].base == b && handlers[i].id == id) handlers[i].h = NULL;
    }
    return ESP_OK;
}
void shim_event_fire(esp_event_base_t b, int32_t id, void *data)
{
    for (size_t i = 0; i < sizeof(handlers) / sizeof(handlers[0]); i++) {
        if (handlers[i].h && handlers[i].base == b && (handlers[i].id == id || handlers[i].id == ESP_EVENT_ANY_ID)) {
            esp_event_handler_t h = handlers[i].h;
            h(handlers[i].arg, b, id, data);
        }
    }
}
/* Events are never dispatched; an instance handle is just a non-NULL token. */
esp_err_t esp_event_handler_instance_register(esp_event_base_t b, int32_t id, esp_event_handler_t h, void *a,
        esp_event_handler_instance_t *inst) { (void)b; (void)id; (void)h; (void)a; if (inst) *inst = (void *)1; return ESP_OK; }
esp_err_t esp_event_handler_instance_unregister(esp_event_base_t b, int32_t id, esp_event_handler_instance_t inst) { (void)b; (void)id; (void)inst; return ESP_OK; }
TickType_t xTaskGetTickCount(void) { return 0; }

/* No SNTP on the host: time is never "synced", so time-stamped reports are skipped as on a fresh device. */
bool esp_rmaker_time_check(void) { return false; }
/* Secure boot is reported disabled (shim esp_secure_boot.h), so no digest is ever allocated. */
char **esp_rmaker_get_secure_boot_digest(void) { return NULL; }
esp_err_t esp_rmaker_secure_boot_digest_free(char **digest) { (void)digest; return ESP_OK; }
/* The agent is reported as fully started (connected to the cloud), as when cloud messages arrive. */
esp_rmaker_state_t esp_rmaker_get_state(void) { return ESP_RMAKER_STATE_STARTED; }
esp_err_t esp_rmaker_time_sync_init(esp_rmaker_time_config_t *config) { (void)config; return ESP_OK; }
bool esp_rmaker_connectivity_is_enabled(void) { return false; }
esp_err_t esp_rmaker_connectivity_update_lwt(const char *group_id) { (void)group_id; return ESP_OK; }
ESP_EVENT_DEFINE_BASE(RMAKER_COMMON_EVENT);

/* FreeRTOS timers (see shim/include/freertos/timers.h): never fire. */
#include <freertos/timers.h>
struct shim_timer { void *id; };
TimerHandle_t xTimerCreate(const char *name, TickType_t period, UBaseType_t reload, void *id, TimerCallbackFunction_t cb)
{
    (void)name; (void)period; (void)reload; (void)cb;
    struct shim_timer *t = calloc(1, sizeof(*t));
    if (t) t->id = id;
    return t;
}
BaseType_t xTimerStart(TimerHandle_t t, TickType_t w) { (void)t; (void)w; return pdPASS; }
BaseType_t xTimerStop(TimerHandle_t t, TickType_t w) { (void)t; (void)w; return pdPASS; }
BaseType_t xTimerDelete(TimerHandle_t t, TickType_t w) { (void)w; free(t); return pdPASS; }
BaseType_t xTimerChangePeriod(TimerHandle_t t, TickType_t p, TickType_t w) { (void)t; (void)p; (void)w; return pdPASS; }
BaseType_t xTimerReset(TimerHandle_t t, TickType_t w) { (void)t; (void)w; return pdPASS; }
void *pvTimerGetTimerID(TimerHandle_t t) { return t ? ((struct shim_timer *)t)->id : NULL; }

/* rmaker_common work queue: run the work synchronously (single-threaded host). */
#include <esp_rmaker_work_queue.h>
esp_err_t esp_rmaker_work_queue_add_task(esp_rmaker_work_fn_t fn, void *priv) { if (fn) fn(priv); return ESP_OK; }
esp_err_t nvs_erase_all(nvs_handle_t h) { (void)h; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_entry_find(const char *p, const char *ns, nvs_type_t t, nvs_iterator_t *it) { (void)p; (void)ns; (void)t; if (it) *it = NULL; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_entry_next(nvs_iterator_t *it) { if (it) *it = NULL; return ESP_ERR_NVS_NOT_FOUND; }
esp_err_t nvs_entry_info(const nvs_iterator_t it, nvs_entry_info_t *info) { (void)it; (void)info; return ESP_ERR_NVS_NOT_FOUND; }
void nvs_release_iterator(nvs_iterator_t it) { (void)it; }

/* FreeRTOS mutexes: single-threaded host, always available. */
#include <freertos/semphr.h>
static int shim_mutex_token;
SemaphoreHandle_t xSemaphoreCreateMutex(void) { return &shim_mutex_token; }
BaseType_t xSemaphoreTake(SemaphoreHandle_t s, TickType_t w) { (void)s; (void)w; return pdTRUE; }
BaseType_t xSemaphoreGive(SemaphoreHandle_t s) { (void)s; return pdTRUE; }
void vSemaphoreDelete(SemaphoreHandle_t s) { (void)s; }

/* Provisioning manager endpoints (see shim/include/network_provisioning/manager.h). */
#include <network_provisioning/manager.h>
ESP_EVENT_DEFINE_BASE(NETWORK_PROV_EVENT);
ESP_EVENT_DEFINE_BASE(RMAKER_EVENT);
static struct { char *name; protocomm_req_handler_t h; void *ctx; } eps[8];
esp_err_t network_prov_mgr_endpoint_create(const char *ep_name) { (void)ep_name; return ESP_OK; }
esp_err_t network_prov_mgr_endpoint_register(const char *ep_name, protocomm_req_handler_t h, void *ctx)
{
    for (int i = 0; i < 8; i++) {
        if (!eps[i].name || strcmp(eps[i].name, ep_name) == 0) {
            if (!eps[i].name) eps[i].name = strdup(ep_name);
            eps[i].h = h; eps[i].ctx = ctx; return ESP_OK;
        }
    }
    return ESP_ERR_NO_MEM;
}
void network_prov_mgr_endpoint_unregister(const char *ep_name) { (void)ep_name; }
int shim_endpoint_call(const char *ep_name, const uint8_t *in, ssize_t inlen, uint8_t **out, ssize_t *outlen)
{
    for (int i = 0; i < 8; i++) {
        if (eps[i].name && strcmp(eps[i].name, ep_name) == 0) return eps[i].h(1, in, inlen, out, outlen, eps[i].ctx);
    }
    return -1;
}
