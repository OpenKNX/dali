#include "Nvs.h"
#if defined(DALI_ARCH_ESP32)

namespace Dali
{
    namespace Storage
    {
        Nvs::~Nvs()
        {
            if (_open) nvs_close(_handle);
        }

        bool Nvs::open()
        {
            if (_open) return true;
            esp_err_t err = nvs_open(_namespace, NVS_READWRITE, &_handle);
            if (err != ESP_OK)
            {
                DALI_LOGE("Storage: nvs_open(%s) failed: %s", _namespace, esp_err_to_name(err));
                return false;
            }
            _open = true;
            return true;
        }

        bool Nvs::readRaw(const char *key, uint8_t *data, size_t size)
        {
            if (!open()) return false;
            size_t length = size;
            esp_err_t err = nvs_get_blob(_handle, key, data, &length);
            if (err == ESP_ERR_NVS_NOT_FOUND) return false;
            if (err != ESP_OK)
            {
                DALI_LOGW("Storage: nvs_get_blob(%s) failed: %s", key, esp_err_to_name(err));
                return false;
            }
            return length == size;
        }

        bool Nvs::writeRaw(const char *key, const uint8_t *data, size_t size)
        {
            if (!open()) return false;
            esp_err_t err = nvs_set_blob(_handle, key, data, size);
            if (err == ESP_OK) err = nvs_commit(_handle);
            if (err != ESP_OK)
            {
                DALI_LOGE("Storage: writing %s failed: %s", key, esp_err_to_name(err));
                return false;
            }
            return true;
        }
    } // namespace Storage
} // namespace Dali
#endif
