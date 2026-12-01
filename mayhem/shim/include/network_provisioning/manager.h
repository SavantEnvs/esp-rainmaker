/* Host shim of the network_provisioning manager: endpoints are recorded so the fixture can hand
 * provisioning-endpoint (protocomm) messages to the handler the component registered. */
#pragma once
#include <stdint.h>
#include <sys/types.h>
#include <esp_err.h>
#include <esp_event.h>
ESP_EVENT_DECLARE_BASE(NETWORK_PROV_EVENT);
typedef enum { NETWORK_PROV_INIT, NETWORK_PROV_START, NETWORK_PROV_END, NETWORK_PROV_DEINIT } network_prov_cb_event_t;
typedef int (*protocomm_req_handler_t)(uint32_t session_id, const uint8_t *inbuf, ssize_t inlen,
        uint8_t **outbuf, ssize_t *outlen, void *priv_data);
esp_err_t network_prov_mgr_endpoint_create(const char *ep_name);
esp_err_t network_prov_mgr_endpoint_register(const char *ep_name, protocomm_req_handler_t handler, void *user_ctx);
void network_prov_mgr_endpoint_unregister(const char *ep_name);
