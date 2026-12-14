#include "LittleFs.h"
#if defined(ARDUINO)
  #include <LittleFS.h>
  #include <stdio.h>

namespace Dali
{
    namespace Storage
    {
        void LittleFs::path(const char *key, char *buffer, size_t size) const
        {
            snprintf(buffer, size, "%s%s", _prefix, key);
        }

        bool LittleFs::readRaw(const char *key, uint8_t *data, size_t size)
        {
            char name[48];
            path(key, name, sizeof(name));
            if (!LittleFS.exists(name)) return false;

            File file = LittleFS.open(name, "r");
            if (!file) return false;
            const bool ok = file.size() == size && file.read(data, size) == size;
            file.close();
            return ok;
        }

        bool LittleFs::writeRaw(const char *key, const uint8_t *data, size_t size)
        {
            char name[48];
            path(key, name, sizeof(name));

            File file = LittleFS.open(name, "w");
            if (!file)
            {
                DALI_LOGE("Storage: cannot open %s", name);
                return false;
            }
            const bool ok = file.write(data, size) == size;
            file.close();
            return ok;
        }
    } // namespace Storage
} // namespace Dali
#endif
