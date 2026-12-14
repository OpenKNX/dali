#include "Bank1.h"
#include <string.h>

namespace Dali
{
    namespace MemoryBanks
    {
        Bank1::Bank1() : Base(1, LAST_LOCATION)
        {
            memset(_data, 0xFF, sizeof(_data)); // factory default
        }

        bool Bank1::readLocation(uint8_t location, uint8_t &value)
        {
            if (location < FIRST_DATA_LOCATION) return false; // 0x01 indicator byte: not implemented
            value = _data[location - FIRST_DATA_LOCATION];
            return true;
        }

        bool Bank1::writeLocation(uint8_t location, uint8_t value, bool locked)
        {
            if (location < FIRST_DATA_LOCATION) return false;
            if (locked) return false; // all data locations are lockable

            uint8_t &target = _data[location - FIRST_DATA_LOCATION];
            if (target != value)
            {
                target = value;
                markDirty();
            }
            return true;
        }

        void Bank1::oemGtin(uint8_t gtin[6]) const
        {
            memcpy(gtin, &_data[0x03 - FIRST_DATA_LOCATION], 6);
        }

        void Bank1::oemId(uint8_t id[8]) const
        {
            memcpy(id, &_data[0x09 - FIRST_DATA_LOCATION], 8);
        }
    } // namespace MemoryBanks
} // namespace Dali
