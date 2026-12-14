#include "Base.h"
#include <string.h>

namespace Dali
{
    namespace Storage
    {
        // Record: magic, version, size, CRC32 (little endian, over version, size and data), data
        static constexpr uint8_t RECORD_MAGIC = 0xDA;
        static constexpr size_t RECORD_HEADER_SIZE = 7;

        uint32_t Base::crc32(const uint8_t *data, size_t size, uint32_t crc)
        {
            crc = ~crc;
            for (size_t i = 0; i < size; i++)
            {
                crc ^= data[i];
                for (int bit = 0; bit < 8; bit++)
                    crc = (crc >> 1) ^ (0xEDB88320UL & (0UL - (crc & 1)));
            }
            return ~crc;
        }

        bool Base::load(const char *key, uint8_t version, uint8_t *data, size_t size)
        {
            if (size > DATA_MAX_SIZE) return false;

            uint8_t record[RECORD_HEADER_SIZE + DATA_MAX_SIZE];
            if (!readRaw(key, record, RECORD_HEADER_SIZE + size)) return false;

            if (record[0] != RECORD_MAGIC || record[1] != version || record[2] != size) return false;

            const uint32_t crc = (uint32_t)record[3] | ((uint32_t)record[4] << 8) | ((uint32_t)record[5] << 16) | ((uint32_t)record[6] << 24);
            uint32_t expected = crc32(&record[1], 2);
            expected = crc32(&record[RECORD_HEADER_SIZE], size, expected);
            if (crc != expected)
            {
                DALI_LOGW("Storage: CRC error in %s", key);
                return false;
            }

            memcpy(data, &record[RECORD_HEADER_SIZE], size);
            return true;
        }

        bool Base::save(const char *key, uint8_t version, const uint8_t *data, size_t size)
        {
            if (size > DATA_MAX_SIZE) return false;

            uint8_t record[RECORD_HEADER_SIZE + DATA_MAX_SIZE];
            record[0] = RECORD_MAGIC;
            record[1] = version;
            record[2] = (uint8_t)size;
            memcpy(&record[RECORD_HEADER_SIZE], data, size);

            uint32_t crc = crc32(&record[1], 2);
            crc = crc32(data, size, crc);
            record[3] = crc & 0xFF;
            record[4] = (crc >> 8) & 0xFF;
            record[5] = (crc >> 16) & 0xFF;
            record[6] = (crc >> 24) & 0xFF;

            return writeRaw(key, record, RECORD_HEADER_SIZE + size);
        }
    } // namespace Storage
} // namespace Dali
