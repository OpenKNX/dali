#pragma once
#include "Dali/BusUnitInfo.h"
#include "Dali/MemoryBanks/Base.h"

namespace Dali
{
    namespace MemoryBanks
    {
        /**
         * Memory bank 0, mandatory (IEC 62386-102 9.10.7, Table 10). Read-only, owned by the slave.
         * Locations 0x03-0x19 come from the BusUnitInfo shared by all slaves of the bus unit,
         * 0x1A is the index of the slave in the bus unit. 0x1B-0x7F are reserved (answer NO).
         */
        class Bank0 : public Base
        {
            static const BusUnitInfo DEFAULT_INFO;

            const BusUnitInfo *_info = &DEFAULT_INFO;
            uint8_t _index = 0;
            uint8_t _lastBank = 0;

          protected:
            bool readLocation(uint8_t location, uint8_t &value) override;
            bool hasLockByte() const override { return false; }

          public:
            /** IEC 62386-101 version of the bus unit (4.2: major in bits 7-2, minor in bits 1-0). */
            static constexpr uint8_t VERSION_101 = 0x08; // 2.0
            /** IEC 62386-102 version, also the answer to QUERY VERSION NUMBER. */
            static constexpr uint8_t VERSION_102 = 0x08; // 2.0

            Bank0() : Base(0, 0x7F) {}

            void busUnit(const BusUnitInfo &info, uint8_t index)
            {
                _info = &info;
                _index = index;
            }
            const BusUnitInfo &busUnit() const { return *_info; }
            uint8_t index() const { return _index; }

            /** Number of the last accessible memory bank (location 0x02), set by the slave. */
            void lastBank(uint8_t bank) { _lastBank = bank; }
        };
    } // namespace MemoryBanks
} // namespace Dali
