#pragma once
#include "Dali/Platform.h"

namespace Dali
{
    /**
     * Data of the bus unit (the physical device) shown in memory bank 0 (IEC 62386-102 9.10.7, Table 10).
     * All logical units (slaves) of one bus unit share the same object, so locations 0x03-0x19 are
     * equal for all of them. Filled in by the application, e.g. from Kconfig, eFuses or factory data.
     * The object is not copied and must outlive the slaves.
     */
    struct BusUnitInfo
    {
        /** GTIN, most significant byte first (locations 0x03-0x08). */
        uint8_t gtin[6] = {0, 0, 0, 0, 0, 0};
        /** Identification (serial) number, least significant byte in id[7] (locations 0x0B-0x12). */
        uint8_t id[8] = {0, 0, 0, 0, 0, 0, 0, 0};
        /** Firmware version (locations 0x09/0x0A). */
        uint8_t firmwareMajor = 0;
        uint8_t firmwareMinor = 0;
        /** Hardware version (locations 0x13/0x14). */
        uint8_t hardwareMajor = 0;
        uint8_t hardwareMinor = 0;
        /** Number of logical control gear units (slaves) in the bus unit, 1-64 (location 0x19). */
        uint8_t controlGearUnits = 1;
        /** Number of logical control device units (IEC 62386-103) in the bus unit, 0-64 (location 0x18). */
        uint8_t controlDeviceUnits = 0;
        /** IEC 62386-103 version of the control devices, 0xFF = none (location 0x17). */
        uint8_t version103 = 0xFF;

        /** Sets the GTIN from a number (max. 48 bit). */
        void setGtin(uint64_t value)
        {
            for (int i = 5; i >= 0; i--)
            {
                gtin[i] = value & 0xFF;
                value >>= 8;
            }
        }

        /** Sets the identification number from a number. */
        void setId(uint64_t value)
        {
            for (int i = 7; i >= 0; i--)
            {
                id[i] = value & 0xFF;
                value >>= 8;
            }
        }
    };
} // namespace Dali
