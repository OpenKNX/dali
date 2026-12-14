#include "Slave.h"
#include "Dali/Commands.h"

namespace Dali
{
    // Address bytes of special commands used here (101CCCC1 / 110CCCC1)
    static constexpr uint8_t SPECIAL_TERMINATE = 0xA1;
    static constexpr uint8_t SPECIAL_SET_DTR0 = 0xA3;
    static constexpr uint8_t SPECIAL_INITIALISE = 0xA5;
    static constexpr uint8_t SPECIAL_RANDOMISE = 0xA7;
    static constexpr uint8_t SPECIAL_COMPARE = 0xA9;
    static constexpr uint8_t SPECIAL_WITHDRAW = 0xAB;
    static constexpr uint8_t SPECIAL_SEARCHADDRH = 0xB1;
    static constexpr uint8_t SPECIAL_SEARCHADDRM = 0xB3;
    static constexpr uint8_t SPECIAL_SEARCHADDRL = 0xB5;
    static constexpr uint8_t SPECIAL_PROGRAM_SHORT_ADDRESS = 0xB7;
    static constexpr uint8_t SPECIAL_VERIFY_SHORT_ADDRESS = 0xB9;
    static constexpr uint8_t SPECIAL_QUERY_SHORT_ADDRESS = 0xBB;
    static constexpr uint8_t SPECIAL_ENABLE_DEVICE_TYPE = 0xC1;
    static constexpr uint8_t SPECIAL_SET_DTR1 = 0xC3;
    static constexpr uint8_t SPECIAL_SET_DTR2 = 0xC5;

    static constexpr uint8_t YES = 0xFF;
    static constexpr unsigned long REPEAT_TIMEOUT_US = 100000;              // send twice within 100 ms
    static constexpr unsigned long INITIALISATION_TIMEOUT_US = 900000000UL; // initialisation state ends after 15 min

    Slave::Slave(DataLinkLayer::Base &dll) : _dll(dll)
    {
    }

    bool Slave::addDeviceType(DeviceTypes::Base &deviceType)
    {
        if (_deviceTypeCount >= _deviceTypes.size()) return false;
        if (findDeviceType(deviceType.type())) return false;

        // insert sorted ascending (QUERY NEXT DEVICE TYPE reports in ascending order)
        uint8_t i = _deviceTypeCount;
        while (i > 0 && _deviceTypes[i - 1]->type() > deviceType.type())
        {
            _deviceTypes[i] = _deviceTypes[i - 1];
            i--;
        }
        _deviceTypes[i] = &deviceType;
        _deviceTypeCount++;
        return true;
    }

    DeviceTypes::Base *Slave::findDeviceType(uint8_t type) const
    {
        for (uint8_t i = 0; i < _deviceTypeCount; i++)
            if (_deviceTypes[i]->type() == type) return _deviceTypes[i];
        return nullptr;
    }

    void Slave::init()
    {
        generateLongAddress();
        DALI_LOGI("Slave<%p>: long address 0x%06lX", (void *)this, (unsigned long)_longAddress);

        // power on: go to power on level, device types initialise their outputs with it
        _actualLevel = limitLevel(_powerOnLevel);
        for (uint8_t i = 0; i < _deviceTypeCount; i++)
        {
            _deviceTypes[i]->init(*this);
            DALI_LOGI("Slave<%p>: device type %u", (void *)this, (unsigned)_deviceTypes[i]->type());
        }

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
        if (_initialisationState != InitialisationState::Disabled &&
            (micros() - _initialisationStart) > INITIALISATION_TIMEOUT_US)
        {
            _initialisationState = InitialisationState::Disabled;
            DALI_LOGI("Slave<%p>: initialisation state ended (timeout)", (void *)this);
        }

        for (uint8_t i = 0; i < _deviceTypeCount; i++)
        {
            Outputs::Base *output = _deviceTypes[i]->output();
            if (output) output->process();
        }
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

        // backward frames (answers) are not for control gear
        if (frame.size == 8) return;

        // Send twice (IEC 62386-101 9.4): only two consecutive identical forward frames form a pair.
        // Any other forward frame in between breaks it, also ENABLE DEVICE TYPE, frames to other
        // control gear and 24 bit frames.
        if (_repeatPending && (frame.size != 16 || frame.data != _repeatData))
            _repeatPending = false;

        // 24 bit frames (control devices) are not accepted and do not affect ENABLE DEVICE TYPE.
        if (frame.size != 16) return;

        const uint8_t address = (frame.data >> 8) & 0xFF;
        const uint8_t data = frame.data & 0xFF;
        const bool special = (address & 0xE1) == 0xA1 || (address & 0xE1) == 0xC1;

        // Frames to other control gear are not accepted (IEC 62386-102 9.7.1) and keep ENABLE DEVICE TYPE.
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

        // ENABLE DEVICE TYPE is valid for the next accepted command only (IEC 62386-102 11.7.14).
        // Special commands are accepted by all control gear, so e.g. a DTR0 between EDT and the
        // command cancels it. ENABLE DEVICE TYPE itself sets it again, the first frame of a
        // send-twice extended command keeps it (handleExtendedCommand).
        const uint8_t enabledDeviceType = _enabledDeviceType;
        _enabledDeviceType = DEVICE_TYPE_NONE;

        if (special)
            handleSpecialCommand(frame, address, data);
        else if ((address & 0x01) == 0)
        {
            // YAAAAAA0: direct arc power control, 0xFF (MASK) = stop fading
            if (data != 0xFF) setLevel(limitLevel(data));
        }
        else if (data >= 224)
            handleExtendedCommand(frame, data, enabledDeviceType);
        else
            handleCommand(frame, data, enabledDeviceType);
    }

    void Slave::handleSpecialCommand(const Frame &frame, uint8_t command, uint8_t data)
    {
        switch (command)
        {
            case SPECIAL_TERMINATE:
            case SPECIAL_INITIALISE:
            case SPECIAL_RANDOMISE:
            case SPECIAL_COMPARE:
            case SPECIAL_WITHDRAW:
            case SPECIAL_SEARCHADDRH:
            case SPECIAL_SEARCHADDRM:
            case SPECIAL_SEARCHADDRL:
            case SPECIAL_PROGRAM_SHORT_ADDRESS:
            case SPECIAL_VERIFY_SHORT_ADDRESS:
            case SPECIAL_QUERY_SHORT_ADDRESS:
                handleAddressingCommand(frame, command, data);
                break;

            case SPECIAL_SET_DTR0:
                _dtr0 = data;
                break;
            case SPECIAL_SET_DTR1:
                _dtr1 = data;
                break;
            case SPECIAL_SET_DTR2:
                _dtr2 = data;
                break;
            case SPECIAL_ENABLE_DEVICE_TYPE:
                _enabledDeviceType = data;
                break;
            default:
                // TODO: PING, PHYSICAL SELECTION, WRITE MEMORY LOCATION
                break;
        }
    }

    void Slave::handleAddressingCommand(const Frame &frame, uint8_t command, uint8_t data)
    {
        if (command == SPECIAL_INITIALISE)
        {
            // send twice; data: 0x00 = all, 0xFF = without short address, 0AAAAAA1 = this short address
            if (!confirmRepeated(frame, DEVICE_TYPE_NONE)) return;

            bool selected = false;
            if (data == 0x00)
                selected = true;
            else if (data == 0xFF)
                selected = _shortAddress == DALI_SHORT_ADDRESS_NONE;
            else if ((data & 0x81) == 0x01)
                selected = _shortAddress != DALI_SHORT_ADDRESS_NONE && (data >> 1) == _shortAddress;

            // not selected: no change, the timer is not restarted either (IEC 62386-102 11.7.4)
            if (!selected) return;

            // DISABLED -> ENABLED, WITHDRAWN stays WITHDRAWN; the 15 min timer restarts (9.14.2)
            if (_initialisationState == InitialisationState::Disabled) _initialisationState = InitialisationState::Enabled;
            _initialisationStart = micros();
            DALI_LOGI("Slave<%p>: initialisation state enabled", (void *)this);
            return;
        }

        // all other addressing commands only in initialisation state
        if (_initialisationState == InitialisationState::Disabled) return;

        switch (command)
        {
            case SPECIAL_TERMINATE:
                _initialisationState = InitialisationState::Disabled;
                break;

            case SPECIAL_RANDOMISE:
                // send twice
                if (!confirmRepeated(frame, DEVICE_TYPE_NONE)) return;
                generateLongAddress();
                DALI_LOGI("Slave<%p>: new long address 0x%06lX", (void *)this, (unsigned long)_longAddress);
                break;

            case SPECIAL_COMPARE:
                if (_initialisationState == InitialisationState::Enabled && _longAddress <= _searchAddress) answer(YES);
                break;

            case SPECIAL_WITHDRAW:
                if (_initialisationState == InitialisationState::Enabled && _longAddress == _searchAddress)
                    _initialisationState = InitialisationState::Withdrawn;
                break;

            case SPECIAL_SEARCHADDRH:
                _searchAddress = (_searchAddress & 0x00FFFF) | ((uint32_t)data << 16);
                break;
            case SPECIAL_SEARCHADDRM:
                _searchAddress = (_searchAddress & 0xFF00FF) | ((uint32_t)data << 8);
                break;
            case SPECIAL_SEARCHADDRL:
                _searchAddress = (_searchAddress & 0xFFFF00) | data;
                break;

            case SPECIAL_PROGRAM_SHORT_ADDRESS:
                if (_longAddress != _searchAddress) break;
                if (data == 0xFF)
                    shortAddress(DALI_SHORT_ADDRESS_NONE);
                else if ((data & 0x81) == 0x01) // 0AAAAAA1
                    shortAddress(data >> 1);
                break;

            case SPECIAL_VERIFY_SHORT_ADDRESS:
                // also in WITHDRAWN, without comparing the search address (11.7.12)
                if ((data & 0x81) == 0x01 && _shortAddress == (data >> 1)) answer(YES);
                break;

            case SPECIAL_QUERY_SHORT_ADDRESS:
                if (_longAddress != _searchAddress) break;
                answer(_shortAddress == DALI_SHORT_ADDRESS_NONE ? 0xFF : (uint8_t)((_shortAddress << 1) | 0x01));
                break;

            default:
                break;
        }
    }

    void Slave::handleCommand(const Frame &frame, uint8_t command, uint8_t enabledDeviceType)
    {
        // Configuration commands 32-129 must be received twice
        if (command >= DEVICE_RESET && command <= ENABLE_WRITE_MEMORY && !confirmRepeated(frame, DEVICE_TYPE_NONE)) return;

        if (command >= ADD_TO_GROUP && command < ADD_TO_GROUP + 16)
        {
            groups(_groups | (1 << (command - ADD_TO_GROUP)));
            return;
        }
        if (command >= REMOVE_FROM_GROUP && command < REMOVE_FROM_GROUP + 16)
        {
            groups(_groups & ~(1 << (command - REMOVE_FROM_GROUP)));
            return;
        }

        switch (command)
        {
            case OFF:
                setLevel(0);
                break;
            case STEP_UP:
                if (_actualLevel != 0 && _actualLevel < _maxLevel) setLevel(_actualLevel + 1);
                break;
            case STEP_DOWN:
                if (_actualLevel != 0 && _actualLevel > _minLevel) setLevel(_actualLevel - 1);
                break;
            case RECALL_MAX:
                setLevel(_maxLevel);
                break;
            case RECALL_MIN:
                setLevel(_minLevel);
                break;
            case STEP_DOWN_AND_OFF:
                if (_actualLevel == 0) break;
                setLevel(_actualLevel <= _minLevel ? 0 : _actualLevel - 1);
                break;
            case ON_AND_STEP_UP:
                if (_actualLevel == 0)
                    setLevel(_minLevel);
                else if (_actualLevel < _maxLevel)
                    setLevel(_actualLevel + 1);
                break;

            case DEVICE_RESET:
                for (uint8_t i = 0; i < _deviceTypeCount; i++) _deviceTypes[i]->reset(*this);
                _minLevel = _physicalMinLevel;
                _maxLevel = 254;
                _powerOnLevel = 254;
                groups(0);
                longAddress(DALI_LONG_ADDRESS_NONE);
                setLevel(254);
                break;
            case ARC_TO_DTR:
                _dtr0 = _actualLevel;
                break;
            case DTR_AS_MAX:
            {
                uint8_t level = _dtr0;
                if (level < _minLevel) level = _minLevel;
                if (level > 254) level = 254;
                _maxLevel = level;
                if (_actualLevel > _maxLevel) setLevel(_maxLevel);
                break;
            }
            case DTR_AS_MIN:
            {
                uint8_t level = _dtr0;
                if (level < _physicalMinLevel) level = _physicalMinLevel;
                if (level > _maxLevel) level = _maxLevel;
                _minLevel = level;
                if (_actualLevel != 0 && _actualLevel < _minLevel) setLevel(_minLevel);
                break;
            }
            case DTR_AS_POWER_ON:
                _powerOnLevel = _dtr0;
                break;
            case DTR_AS_SHORT:
                if (_dtr0 == 0xFF)
                    shortAddress(DALI_SHORT_ADDRESS_NONE);
                else if ((_dtr0 & 0x81) == 0x01) // 0AAAAAA1
                    shortAddress(_dtr0 >> 1);
                break;

            case QUERY_STATUS:
            {
                uint8_t status = 0;
                if (_actualLevel != 0) status |= 0x04;                          // bit 2: lamp on
                if (_shortAddress == DALI_SHORT_ADDRESS_NONE) status |= 0x40; // bit 6: short address is MASK
                answer(status);
                break;
            }
            case QUERY_CONTROL_GEAR:
                answer(YES);
                break;
            case QUERY_MISSING_SHORT:
                if (_shortAddress == DALI_SHORT_ADDRESS_NONE) answer(YES);
                break;
            case QUERY_VERSION:
                answer(0x08); // IEC 62386-102 edition 2.0 (DALI-2)
                break;
            case QUERY_DTR:
                answer(_dtr0);
                break;
            case QUERY_DTR1:
                answer(_dtr1);
                break;
            case QUERY_DTR2:
                answer(_dtr2);
                break;
            case QUERY_DEVICE_TYPE:
                _nextDeviceTypeIndex = 0;
                if (_deviceTypeCount == 0)
                    answer(0);
                else if (_deviceTypeCount == 1)
                    answer(_deviceTypes[0]->type());
                else
                    answer(0xFF); // MASK: more than one, use QUERY NEXT DEVICE TYPE
                break;
            case QUERY_NEXT_DEVTYPE:
                if (_deviceTypeCount > 1 && _nextDeviceTypeIndex < _deviceTypeCount)
                    answer(_deviceTypes[_nextDeviceTypeIndex++]->type());
                else
                    answer(254); // no further device type
                break;
            case QUERY_PHYS_MIN:
                answer(_physicalMinLevel);
                break;
            case QUERY_ACTUAL_LEVEL:
                answer(_actualLevel);
                break;
            case QUERY_MAX_LEVEL:
                answer(_maxLevel);
                break;
            case QUERY_MIN_LEVEL:
                answer(_minLevel);
                break;
            case QUERY_POWER_ON_LEVEL:
                answer(_powerOnLevel);
                break;
            case QUERY_GROUPS_0_7:
                answer(_groups & 0xFF);
                break;
            case QUERY_GROUPS_8_15:
                answer(_groups >> 8);
                break;
            case QUERY_ADDRH:
                answer((_longAddress >> 16) & 0xFF);
                break;
            case QUERY_ADDRM:
                answer((_longAddress >> 8) & 0xFF);
                break;
            case QUERY_ADDRL:
                answer(_longAddress & 0xFF);
                break;

            default:
                // TODO: fading (UP, DOWN, fade time/rate), scenes, GO TO LAST, IDENTIFY, memory banks, failure states
                break;
        }
    }

    void Slave::handleExtendedCommand(const Frame &frame, uint8_t command, uint8_t enabledDeviceType)
    {
        // Application extended commands are only valid directly after ENABLE DEVICE TYPE
        if (enabledDeviceType == DEVICE_TYPE_NONE) return;

        DeviceTypes::Base *deviceType = findDeviceType(enabledDeviceType);
        if (!deviceType) return;

        if (deviceType->isConfigCommand(command) && !confirmRepeated(frame, enabledDeviceType))
        {
            // First frame of a send-twice command: the pair counts as one command, ENABLE DEVICE TYPE
            // stays valid for the repetition. Valid sequence: EDT, cmd, cmd (IEC 62386-209 11.3.4.2).
            _enabledDeviceType = enabledDeviceType;
            return;
        }

        DeviceTypes::Answer response;
        deviceType->handleCommand(*this, command, response);
        if (response.send) answer(response.value);
    }

    bool Slave::confirmRepeated(const Frame &frame, uint8_t deviceType)
    {
        if (_repeatPending && _repeatData == frame.data && _repeatDeviceType == deviceType &&
            (frame.timestamp - _repeatTime) <= REPEAT_TIMEOUT_US)
        {
            _repeatPending = false;
            return true;
        }

        _repeatPending = true;
        _repeatData = frame.data;
        _repeatDeviceType = deviceType;
        _repeatTime = frame.timestamp;
        return false;
    }

    void Slave::answer(uint8_t value)
    {
        Frame frame;
        frame.data = value;
        frame.size = 8;
        frame.flags = DALI_FRAME_BACKWARD;
        _dll.transmitFrame(frame);
    }

    uint8_t Slave::limitLevel(uint8_t level) const
    {
        if (level == 0) return 0;
        if (level < _minLevel) return _minLevel;
        if (level > _maxLevel) return _maxLevel;
        return level;
    }

    void Slave::setLevel(uint8_t level)
    {
        if (level == _actualLevel) return;

        const uint8_t oldLevel = _actualLevel;
        _actualLevel = level;
        DALI_LOGI("Slave<%p>: level %u -> %u", (void *)this, (unsigned)oldLevel, (unsigned)level);

        for (uint8_t i = 0; i < _deviceTypeCount; i++)
            _deviceTypes[i]->levelChanged(*this, oldLevel, level);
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
