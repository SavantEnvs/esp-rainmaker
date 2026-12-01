/* Shared fixture for the esp_rainmaker set-params fuzz target and its known-answer test.
 * Only public RainMaker APIs are used to build the node (esp_rmaker_node_create, device/param
 * create, esp_rmaker_params_mqtt_init); the transport is the fake MQTT in mayhem/shim. */
#include <stdlib.h>
#include <string.h>
#include <esp_rmaker_core.h>
#include <esp_rmaker_standard_types.h>
#include "shim.h"
#include "rmaker_fixture.h"

/* esp_rmaker_node_init() (esp_rmaker_core.c) does these two steps plus Wi-Fi/claiming/NVS setup the
 * host lacks; the fixture calls them (esp_rmaker_node_create, esp_rmaker_params_mqtt_init) directly. */
#include "esp_rmaker_internal.h"
#include <esp_rmaker_cmd_resp.h>
#include <esp_rmaker_schedule.h>
#include <esp_rmaker_scenes.h>
#include <esp_rmaker_user_mapping.h>

static const esp_rmaker_param_t *params[16];
static esp_rmaker_param_val_t initial[16];
static int nparams;

/* Apply and report the value, as RainMaker example apps do. */
static esp_err_t write_cb(const esp_rmaker_device_t *device, const esp_rmaker_param_t *param,
        const esp_rmaker_param_val_t val, void *priv, esp_rmaker_write_ctx_t *ctx)
{
    (void)device; (void)priv; (void)ctx;
    return esp_rmaker_param_update_and_report(param, val);
}

static esp_err_t bulk_write_cb(const esp_rmaker_device_t *device, const esp_rmaker_param_write_req_t write_req[],
        uint8_t count, void *priv, esp_rmaker_write_ctx_t *ctx)
{
    (void)device; (void)priv; (void)ctx;
    for (uint8_t i = 0; i < count; i++) {
        esp_rmaker_param_update(write_req[i].param, write_req[i].val);
    }
    return ESP_OK;
}

static esp_rmaker_param_t *add(esp_rmaker_device_t *dev, const char *name, const char *type,
        esp_rmaker_param_val_t val)
{
    esp_rmaker_param_t *p = esp_rmaker_param_create(name, type, val, PROP_FLAG_READ | PROP_FLAG_WRITE);
    if (!p || esp_rmaker_device_add_param(dev, p) != ESP_OK) abort();
    params[nparams] = p;
    initial[nparams] = val;
    nparams++;
    return p;
}

static const char *modes[] = {"Auto", "Cool", "Heat"};

void rmaker_fixture_init(void)
{
    esp_rmaker_node_t *node = esp_rmaker_node_create("Fuzz Node", "Lightbulb");
    if (!node) abort();
    shim_set_node(node);

    esp_rmaker_device_t *light = esp_rmaker_device_create("Light", ESP_RMAKER_DEVICE_LIGHTBULB, NULL);
    esp_rmaker_device_add_cb(light, write_cb, NULL);
    add(light, "Name", ESP_RMAKER_PARAM_NAME, esp_rmaker_str("Light"));
    add(light, "Power", ESP_RMAKER_PARAM_POWER, esp_rmaker_bool(false));
    esp_rmaker_param_t *b = add(light, "Brightness", ESP_RMAKER_PARAM_BRIGHTNESS, esp_rmaker_int(50));
    esp_rmaker_param_add_bounds(b, esp_rmaker_int(0), esp_rmaker_int(100), esp_rmaker_int(1));
    esp_rmaker_param_t *t = add(light, "Temp", ESP_RMAKER_PARAM_TEMPERATURE, esp_rmaker_float(21.5f));
    esp_rmaker_param_add_bounds(t, esp_rmaker_float(-10.0f), esp_rmaker_float(40.0f), esp_rmaker_float(0.5f));
    esp_rmaker_param_t *m = add(light, "Mode", ESP_RMAKER_PARAM_MODE, esp_rmaker_str("Auto"));
    esp_rmaker_param_add_valid_str_list(m, modes, 3);
    esp_rmaker_node_add_device(node, light);

    esp_rmaker_device_t *thing = esp_rmaker_device_create("Thing", "esp.device.other", NULL);
    esp_rmaker_device_add_bulk_cb(thing, bulk_write_cb, NULL);
    add(thing, "Power", ESP_RMAKER_PARAM_POWER, esp_rmaker_bool(true));
    add(thing, "Config", "esp.param.config", esp_rmaker_obj("{\"a\":1}"));
    esp_rmaker_param_t *a = add(thing, "List", "esp.param.list", esp_rmaker_array("[1,2]"));
    esp_rmaker_param_add_array_max_count(a, 8);
    add(thing, "Label", "esp.param.label", esp_rmaker_str(""));
    add(thing, "Level", "esp.param.level", esp_rmaker_int(0));
    esp_rmaker_node_add_device(node, thing);

    /* Standard services a RainMaker app enables (public APIs); their params arrive via set-params. */
    if (esp_rmaker_schedule_enable() != ESP_OK) abort();
    if (esp_rmaker_scenes_enable() != ESP_OK) abort();

    if (esp_rmaker_params_mqtt_init() != ESP_OK) abort();
    /* What esp_rmaker_start() enables with CONFIG_ESP_RMAKER_CMD_RESP_ENABLE + PARAM_CMD_RESP_ENABLE:
     * the "to-node" command topic and the set-params command (id 1). */
    if (esp_rmaker_cmd_response_enable() != ESP_OK) abort();
    if (esp_rmaker_param_cmd_resp_enable() != ESP_OK) abort();
    /* User-node mapping: what esp_rmaker_node_init() + provisioning set up; the "cloud_user_assoc"
     * endpoint handler is registered through the shim's provisioning manager. */
    if (esp_rmaker_user_node_mapping_init() != ESP_OK) abort();
    if (esp_rmaker_user_mapping_endpoint_register() != ESP_OK) abort();
    rmaker_fixture_reset();
}

/* Defined next to the services' own sources (rmaker_schedule_tu.c, rmaker_scenes_tu.c): free every
 * schedule/scene straight from the service's list and report the now-empty list. */
void rmaker_fixture_schedule_clear(void);
void rmaker_fixture_scenes_clear(void);

/* The reported list must be "[]" after the clear; anything else means state would leak to the next input. */
static void check_empty(const char *svc, const char *param_name)
{
    const esp_rmaker_device_t *dev = esp_rmaker_node_get_device_by_name(esp_rmaker_get_node(), svc);
    const esp_rmaker_param_t *p = dev ? esp_rmaker_device_get_param_by_name(dev, param_name) : NULL;
    const esp_rmaker_param_val_t *v = p ? esp_rmaker_param_get_val((esp_rmaker_param_t *)p) : NULL;
    if (!v || !v->val.s || strcmp(v->val.s, "[]") != 0) abort();
}

void rmaker_fixture_reset(void)
{
    /* Mapping state back to "done" (init with no stored user id); the next mapping request frees the
     * previous request's data itself. */
    esp_rmaker_user_node_mapping_deinit();
    esp_rmaker_user_node_mapping_init();
    rmaker_fixture_schedule_clear();
    rmaker_fixture_scenes_clear();
    check_empty("Schedule", "Schedules");
    check_empty("Scenes", "Scenes");
    for (int i = 0; i < nparams; i++) {
        esp_rmaker_param_update(params[i], initial[i]);
    }
    /* Flush the change flags the reset just set, then forget what was published. */
    esp_rmaker_report_updated_params();
    shim_mqtt_reset_published();
}
