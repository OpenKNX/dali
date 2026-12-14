#pragma once
#include "Dali/Platform.h"
#if defined(ARDUINO)
  #include "Dali/Storage/Base.h"

namespace Dali
{
    namespace Storage
    {
        /**
         * Storage in files of LittleFS (Arduino), e.g. for the RP2040 (arduino-pico), which has no NVS.
         * Every key is one file "<prefix><key>". LittleFS spreads the writes over the flash and keeps the
         * old file if power fails while writing.
         * The application has to call LittleFS.begin() before Slave::init().
         *
         * RP2040: while the flash is written, code from flash is stalled. The bit timing is done by the PIO,
         * the slave saves deferred and only while the bus is idle (Slave::process()).
         */
        class LittleFs : public Base
        {
            const char *_prefix;

            void path(const char *key, char *buffer, size_t size) const;

          protected:
            bool readRaw(const char *key, uint8_t *data, size_t size) override;
            bool writeRaw(const char *key, const uint8_t *data, size_t size) override;

          public:
            /** prefix: start of the file names, e.g. "/dali_". The string must outlive the object. */
            explicit LittleFs(const char *prefix = "/dali_") : _prefix(prefix) {}
        };
    } // namespace Storage
} // namespace Dali
#endif
