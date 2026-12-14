#include "Slave.h"

namespace Dali
{
    Slave::Slave(DataLinkLayer &dll) : _dll(dll)
    {
    }

    void Slave::init()
    {
        generateLongAddress();
        DALI_LOGI("Slave<%p>: long address 0x%06lX", (void *)this, (unsigned long)_longAddress);

        _dll.registerMonitor([this](Frame frame) { this->receivedFrame(frame); });
    }

    void Slave::generateLongAddress()
    {
        // 0xFFFFFF is MASK and must not be used as random address
        do
        {
            _longAddress = daliRandom32() & 0xFFFFFF;
        } while (_longAddress == DALI_LONG_ADDRESS_NONE);
    }

    void Slave::process()
    {
    }

    void Slave::receivedFrame(Frame frame)
    {
        // Errors (incl. collisions) of frames sent on this bus are not processed.
        if (frame.flags & DALI_FRAME_ERROR)
        {
            DALI_LOGD("Slave<%p>: dropped frame 0x%08lX (size: %u, flags: 0x%02X)",
                      (void *)this,
                      (unsigned long)frame.data,
                      (unsigned)frame.size,
                      (unsigned)frame.flags);
            return;
        }

        if (!isAddressed(frame))
        {
            DALI_LOGD("Slave<%p>: ignored frame 0x%08lX (size: %u, flags: 0x%02X)",
                      (void *)this,
                      (unsigned long)frame.data,
                      (unsigned)frame.size,
                      (unsigned)frame.flags);
            return;
        }

        DALI_LOGI("Slave<%p>: Frame 0x%08lX (size: %u, flags: 0x%02X, ts: %lu)",
               (void *)this,
               (unsigned long)frame.data,
               (unsigned)frame.size,
               (unsigned)frame.flags,
               (unsigned long)frame.timestamp);
    }

    bool Slave::isAddressed(const Frame &frame) const
    {
        // Only 16 bit forward frames are for control gear
        // (8 bit = backward frame, 24 bit = control device).
        if (frame.size != 16) return false;

        const uint8_t address = (frame.data >> 8) & 0xFF;

        // 0AAAAAAS: short address 0-63
        if ((address & 0x80) == 0x00)
        {
            const uint8_t shortAddress = (address >> 1) & 0x3F;
            return _shortAddress != DALI_SHORT_ADDRESS_NONE && shortAddress == _shortAddress;
        }

        // 100GGGGS: group 0-15
        if ((address & 0xE0) == 0x80)
        {
            const uint8_t group = (address >> 1) & 0x0F;
            return (_groups >> group) & 0x01;
        }

        // 1111111S: broadcast
        if ((address & 0xFE) == 0xFE) return true;

        // 1111110S: broadcast unaddressed (DALI-2), only for slaves without short address
        if ((address & 0xFE) == 0xFC) return _shortAddress == DALI_SHORT_ADDRESS_NONE;

        // 101CCCC1, 110CCCC1: special commands (INITIALISE, RANDOMISE, DTR, ...), for all slaves
        if ((address & 0xE1) == 0xA1 || (address & 0xE1) == 0xC1) return true;

        // 111xxxxx (0xE0-0xFB): reserved
        return false;
    }
}; // namespace Dali
