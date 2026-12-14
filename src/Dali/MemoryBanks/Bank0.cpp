#include "Bank0.h"

namespace Dali
{
    namespace MemoryBanks
    {
        const BusUnitInfo Bank0::DEFAULT_INFO{};

        bool Bank0::readLocation(uint8_t location, uint8_t &value)
        {
            const BusUnitInfo &info = *_info;

            if (location >= 0x03 && location <= 0x08)
            {
                value = info.gtin[location - 0x03];
                return true;
            }
            if (location >= 0x0B && location <= 0x12)
            {
                value = info.id[location - 0x0B];
                return true;
            }

            switch (location)
            {
                case 0x01: return false; // reserved, answer NO
                case 0x02: value = _lastBank; return true;
                case 0x09: value = info.firmwareMajor; return true;
                case 0x0A: value = info.firmwareMinor; return true;
                case 0x13: value = info.hardwareMajor; return true;
                case 0x14: value = info.hardwareMinor; return true;
                case 0x15: value = VERSION_101; return true;
                case 0x16: value = VERSION_102; return true;
                case 0x17: value = info.version103; return true;
                case 0x18: value = info.controlDeviceUnits; return true;
                case 0x19: value = info.controlGearUnits; return true;
                case 0x1A: value = _index; return true;
                default: return false; // 0x1B (bus unit configuration, optional), 0x1C-0x7F reserved
            }
        }
    } // namespace MemoryBanks
} // namespace Dali
