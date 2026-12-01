/* Host shim of ESP-IDF NVS: every open fails, so values are never persisted or restored. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <esp_err.h>
typedef uint32_t nvs_handle_t;
typedef nvs_handle_t nvs_handle;
typedef enum { NVS_READONLY, NVS_READWRITE } nvs_open_mode_t;
esp_err_t nvs_open(const char *ns, nvs_open_mode_t m, nvs_handle_t *h);
esp_err_t nvs_open_from_partition(const char *part, const char *ns, nvs_open_mode_t m, nvs_handle_t *h);
void nvs_close(nvs_handle_t h);
esp_err_t nvs_commit(nvs_handle_t h);
esp_err_t nvs_erase_key(nvs_handle_t h, const char *k);
esp_err_t nvs_get_blob(nvs_handle_t h, const char *k, void *v, size_t *l);
esp_err_t nvs_set_blob(nvs_handle_t h, const char *k, const void *v, size_t l);
esp_err_t nvs_get_str(nvs_handle_t h, const char *k, char *v, size_t *l);
esp_err_t nvs_set_str(nvs_handle_t h, const char *k, const char *v);
esp_err_t nvs_get_u8(nvs_handle_t h, const char *k, uint8_t *v);
esp_err_t nvs_set_u8(nvs_handle_t h, const char *k, uint8_t v);
esp_err_t nvs_get_i32(nvs_handle_t h, const char *k, int32_t *v);
esp_err_t nvs_set_i32(nvs_handle_t h, const char *k, int32_t v);
esp_err_t nvs_erase_all(nvs_handle_t h);
typedef enum { NVS_TYPE_U8 = 0x01, NVS_TYPE_I32 = 0x14, NVS_TYPE_STR = 0x21, NVS_TYPE_BLOB = 0x42, NVS_TYPE_ANY = 0xff } nvs_type_t;
typedef struct { char namespace_name[16]; char key[16]; nvs_type_t type; } nvs_entry_info_t;
typedef struct nvs_opaque_iterator_t *nvs_iterator_t;
esp_err_t nvs_entry_find(const char *part, const char *ns, nvs_type_t type, nvs_iterator_t *it);
esp_err_t nvs_entry_next(nvs_iterator_t *it);
esp_err_t nvs_entry_info(const nvs_iterator_t it, nvs_entry_info_t *info);
void nvs_release_iterator(nvs_iterator_t it);
