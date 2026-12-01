/* Host environment shim for fuzzing esp_rainmaker off-device: a fake MQTT transport that records
 * subscriptions and publishes, plus the ESP-IDF/NVS services the component calls. */
#pragma once
#include <stddef.h>
#include <esp_rmaker_core.h>
#include <esp_rmaker_mqtt_glue.h>

/* Deliver a message to the callback subscribed to the topic ending with `suffix`.
 * Returns 0 if a subscriber was found. */
int shim_mqtt_deliver(const char *suffix, void *payload, size_t len);
/* Every payload published on a topic ending with `suffix` since shim_mqtt_reset_published(),
 * newline-separated (NULL if none). */
const char *shim_mqtt_published(const char *suffix);
/* Same, with the byte length (payloads may be binary). */
const char *shim_mqtt_published_bytes(const char *suffix, size_t *len);
void shim_mqtt_reset_published(void);
/* The node the shim's esp_rmaker_get_node() returns. */
void shim_set_node(const esp_rmaker_node_t *node);
#include <sys/types.h>
/* Call the protocomm handler registered for provisioning endpoint `ep_name`; -1 if none. */
int shim_endpoint_call(const char *ep_name, const uint8_t *in, ssize_t inlen, uint8_t **out, ssize_t *outlen);
#include <esp_event.h>
/* Call the handlers registered (esp_event_handler_register) for this event base and id. */
void shim_event_fire(esp_event_base_t base, int32_t id, void *data);
