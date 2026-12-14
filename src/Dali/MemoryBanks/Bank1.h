#pragma once
#include "Dali/MemoryBanks/Base.h"

namespace Dali
{
    namespace MemoryBanks
    {
        /**
         * Memory bank 1, optional, for the OEM (e.g. luminaire manufacturer), IEC 62386-102 9.10.8, Table 11.
         * 0x03-0x08: OEM GTIN, 0x09-0x10: OEM identification number. NVM-RW, lockable, factory value 0xFF,
         * RESET MEMORY BANK does not change them (it only locks the bank).
         * Location 0x01 (indicator byte) is not implemented (answer NO).
         * Attach it with Slave::addMemoryBank(), it is persisted by the storage of the slave.
         */
        class Bank1 : public Base
        {
          public:
            static constexpr uint8_t LAST_LOCATION = 0x10;
            static constexpr uint8_t FIRST_DATA_LOCATION = 0x03;
            static constexpr size_t DATA_SIZE = LAST_LOCATION - FIRST_DATA_LOCATION + 1;

          private:
            uint8_t _data[DATA_SIZE];

          protected:
            bool readLocation(uint8_t location, uint8_t &value) override;
            bool writeLocation(uint8_t location, uint8_t value, bool locked) override;

          public:
            Bank1();

            uint8_t *persistentData() override { return _data; }
            size_t persistentSize() const override { return DATA_SIZE; }

            /** OEM GTIN, MSB first. */
            void oemGtin(uint8_t gtin[6]) const;
            /** OEM identification number, LSB in id[7]. */
            void oemId(uint8_t id[8]) const;
        };
    } // namespace MemoryBanks
} // namespace Dali
