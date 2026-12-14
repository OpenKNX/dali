#pragma once
#include <algorithm>
#include <map>
#include <string>
#include <vector>
#include "Dali/Storage/Base.h"

namespace Dali
{
    namespace Storage
    {
        /** Storage in RAM, lost at power off. For tests and devices without non-volatile memory. */
        class Ram : public Base
        {
            std::map<std::string, std::vector<uint8_t>> _records;

          protected:
            bool readRaw(const char *key, uint8_t *data, size_t size) override
            {
                auto it = _records.find(key);
                if (it == _records.end() || it->second.size() != size) return false;
                std::copy(it->second.begin(), it->second.end(), data);
                return true;
            }

            bool writeRaw(const char *key, const uint8_t *data, size_t size) override
            {
                _records[key].assign(data, data + size);
                writes++;
                return true;
            }

          public:
            /** Number of writes, e.g. to check the deferred saving in tests. */
            unsigned writes = 0;

            bool contains(const char *key) const { return _records.count(key) > 0; }
            /** Raw record (header + data), e.g. to damage it in tests. */
            std::vector<uint8_t> *raw(const char *key)
            {
                auto it = _records.find(key);
                return it == _records.end() ? nullptr : &it->second;
            }
            void clear() { _records.clear(); }
        };
    } // namespace Storage
} // namespace Dali
