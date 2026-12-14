#pragma once
#include "Dali/Platform.h"
#if defined(DALI_ARCH_ESP32)
  #include "nvs.h"
  #include "Dali/Storage/Base.h"

namespace Dali
{
    namespace Storage
    {
        /**
         * Storage in the NVS of ESP-IDF (also usable with Arduino-ESP32).
         * The application has to call nvs_flash_init() before Slave::init().
         * NVS spreads the writes over the flash (wear levelling) and keeps the old value if power fails while writing.
         */
        class Nvs : public Base
        {
            const char *_namespace;
            nvs_handle_t _handle = 0;
            bool _open = false;

            bool open();

          protected:
            bool readRaw(const char *key, uint8_t *data, size_t size) override;
            bool writeRaw(const char *key, const uint8_t *data, size_t size) override;

          public:
            /** nvsNamespace: max. 15 characters, the string must outlive the object. */
            explicit Nvs(const char *nvsNamespace = "dali") : _namespace(nvsNamespace) {}
            ~Nvs() override;
        };
    } // namespace Storage
} // namespace Dali
#endif
