#include "Base.h"

namespace Dali
{
    namespace MemoryBanks
    {
        Base::Base(uint8_t number, uint8_t lastLocation)
            : _number(number), _lastLocation(lastLocation < 0x03 ? 0x03 : (lastLocation > 0xFE ? 0xFE : lastLocation))
        {
        }

        bool Base::read(uint8_t location, uint8_t &value)
        {
            if (location == LOCATION_RESERVED || location > _lastLocation) return false;

            switch (location)
            {
                case LOCATION_LAST:
                    value = _lastLocation;
                    return true;
                case LOCATION_LOCK:
                    if (!hasLockByte()) return readLocation(location, value);
                    value = _lockByte;
                    return true;
                default:
                    return readLocation(location, value);
            }
        }

        bool Base::write(uint8_t location, uint8_t value)
        {
            if (location == LOCATION_RESERVED || location > _lastLocation) return false;

            switch (location)
            {
                case LOCATION_LAST:
                    return false; // ROM
                case LOCATION_LOCK:
                    if (!hasLockByte()) return writeLocation(location, value, true);
                    // the lock byte itself is never locked (9.10.2)
                    _lockByte = value;
                    return true;
                default:
                    return writeLocation(location, value, locked());
            }
        }

        bool Base::reset()
        {
            // a bank has to be unlocked to reset lockable and non-lockable locations (11.4.5)
            if (locked()) return false;
            resetLocations();
            _lockByte = LOCK_BYTE_LOCKED; // followed by locking the bank (9.11.2)
            return true;
        }
    } // namespace MemoryBanks
} // namespace Dali
