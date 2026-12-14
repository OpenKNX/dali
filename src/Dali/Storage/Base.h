#pragma once
#include <stddef.h>
#include "Dali/Platform.h"

namespace Dali
{
    namespace Storage
    {
        /**
         * Non-volatile storage for slaves (memory banks, later also the NVM variables of IEC 62386-102 Table 16).
         * One object per device, created by the application and passed to all slaves (Slave::storage()).
         *
         * Platform implementations only store raw blobs under a key (readRaw/writeRaw).
         * load()/save() add a header with layout version, length and CRC32, so every platform detects
         * missing, outdated or damaged data the same way.
         *
         * Implementations: Storage::Ram (tests), Storage::Nvs (ESP-IDF / Arduino-ESP32),
         * Storage::LittleFs (Arduino, e.g. RP2040 with arduino-pico).
         */
        class Base
        {
          public:
            /** Max. length of a key without terminating 0 (NVS limit). */
            static constexpr size_t KEY_MAX_LENGTH = 15;
            /** Max. size of the data of one record. */
            static constexpr size_t DATA_MAX_SIZE = 255;

            virtual ~Base() = default;

            /** Loads a record. false if it is missing, has another version or size, or the CRC is wrong. */
            bool load(const char *key, uint8_t version, uint8_t *data, size_t size);
            /** Saves a record. */
            bool save(const char *key, uint8_t version, const uint8_t *data, size_t size);

            static uint32_t crc32(const uint8_t *data, size_t size, uint32_t crc = 0);

          protected:
            /** Reads exactly size bytes stored under key. false if missing or of another size. */
            virtual bool readRaw(const char *key, uint8_t *data, size_t size) = 0;
            /** Stores size bytes under key (replaces the old value). */
            virtual bool writeRaw(const char *key, const uint8_t *data, size_t size) = 0;
        };
    } // namespace Storage
} // namespace Dali
