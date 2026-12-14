#pragma once
#include <array>
#include "Dali/Platform.h"
#include "Dali/Frame.h"
#include "Dali/DeviceTypes/Base.h"
#include "Dali/DataLinkLayer/Base.h"
#include "Dali/BusUnitInfo.h"
#include "Dali/MemoryBanks/Base.h"
#include "Dali/MemoryBanks/Bank0.h"
#include "Dali/Storage/Base.h"

#ifndef DALI_MAX_DEVICE_TYPES
#define DALI_MAX_DEVICE_TYPES 4
#endif

#ifndef DALI_MAX_MEMORY_BANKS
/** Memory banks in addition to the built-in bank 0. */
#define DALI_MAX_MEMORY_BANKS 4
#endif

#ifndef DALI_NVM_SAVE_DELAY_US
/** Changed non-volatile values are saved after this time without further changes (max. 30 s, IEC 62386-102 9.17). */
#define DALI_NVM_SAVE_DELAY_US 2000000UL
#endif

namespace Dali
{
    /**
     * A DALI slave (control gear) on a bus.
     * The DataLinkLayer is not owned by the slave. Pass the same instance to
     * several slaves so that they share one bus.
     * Device types (DT6, DT7, ...) are attached with addDeviceType().
     */
    class Slave
    {
      public:
        /** Initialisation state for addressing (IEC 62386-102 9.14). */
        enum class InitialisationState : uint8_t
        {
            Disabled,  // normal operation, addressing commands are ignored
            Enabled,   // after INITIALISE, takes part in the search
            Withdrawn, // after WITHDRAW, no longer answers COMPARE
        };

      private:
        DataLinkLayer::Base &_dll;

        /** Short address 0-63, DALI_SHORT_ADDRESS_NONE (0xFF) if not assigned. */
        uint8_t _shortAddress = DALI_SHORT_ADDRESS_NONE;
        /** Long (random) address, 24 bit used (0x000000-0xFFFFFE). */
        uint32_t _longAddress = DALI_LONG_ADDRESS_NONE;
        /** Group membership, bit n = group n (0-15). */
        uint16_t _groups = 0;

        InitialisationState _initialisationState = InitialisationState::Disabled;
        unsigned long _initialisationStart = 0;
        /** Search address for COMPARE, WITHDRAW, PROGRAM/QUERY SHORT ADDRESS, 24 bit. */
        uint32_t _searchAddress = 0xFFFFFF;

        uint8_t _actualLevel = 0;
        uint8_t _powerOnLevel = 254;
        uint8_t _physicalMinLevel = 1;
        uint8_t _minLevel = 1;
        uint8_t _maxLevel = 254;

        uint8_t _dtr0 = 0;
        uint8_t _dtr1 = 0;
        uint8_t _dtr2 = 0;

        /** Device types, sorted ascending by type. */
        std::array<DeviceTypes::Base *, DALI_MAX_DEVICE_TYPES> _deviceTypes{};
        uint8_t _deviceTypeCount = 0;
        /** Index for QUERY NEXT DEVICE TYPE. */
        uint8_t _nextDeviceTypeIndex = 0;
        /** From ENABLE DEVICE TYPE, only valid for the next frame. */
        uint8_t _enabledDeviceType = DEVICE_TYPE_NONE;

        /** Send twice: first frame of a config command. */
        bool _repeatPending = false;
        unsigned long _repeatData = 0;
        uint8_t _repeatDeviceType = DEVICE_TYPE_NONE;
        unsigned long _repeatTime = 0;

        /** Memory bank 0 (mandatory, read-only). */
        MemoryBanks::Bank0 _bank0;
        /** Further memory banks (1, 2-199, 200-255). */
        std::array<MemoryBanks::Base *, DALI_MAX_MEMORY_BANKS> _memoryBanks{};
        uint8_t _memoryBankCount = 0;
        /** writeEnableState (IEC 62386-102 9.10.6.1), set by ENABLE WRITE MEMORY. */
        bool _writeEnabled = false;

        Storage::Base *_storage = nullptr;
        /** A memory bank has unsaved changes since _nvmChangeTime. */
        bool _nvmPending = false;
        unsigned long _nvmChangeTime = 0;

        void receivedFrame(Frame frame);
        /** Checks the address byte of a forward frame. true: frame is for this slave, false: ignore it. */
        bool isAddressed(const Frame &frame) const;

        void handleSpecialCommand(const Frame &frame, uint8_t command, uint8_t data);
        /** INITIALISE, RANDOMISE, COMPARE, ... (only in initialisation state). */
        void handleAddressingCommand(const Frame &frame, uint8_t command, uint8_t data);
        void handleCommand(const Frame &frame, uint8_t command, uint8_t enabledDeviceType);
        void handleExtendedCommand(const Frame &frame, uint8_t command, uint8_t enabledDeviceType);
        /** Config commands must be received twice within 100 ms. true on the second frame. */
        bool confirmRepeated(const Frame &frame, uint8_t deviceType);
        void answer(uint8_t value);

        void setLevel(uint8_t level);
        /** Clamps a level for DAPC (0 stays 0). */
        uint8_t limitLevel(uint8_t level) const;
        DeviceTypes::Base *findDeviceType(uint8_t type) const;

        /** READ MEMORY LOCATION (DTR1, DTR0). */
        void readMemoryLocation();
        /** WRITE MEMORY LOCATION (- NO REPLY) (DTR1, DTR0, data). */
        void writeMemoryLocation(uint8_t data, bool reply);
        /** RESET MEMORY BANK (DTR0). */
        void resetMemoryBanks();
        /** Remembers a change of non-volatile memory bank content for the deferred save. */
        void checkMemoryBankDirty(MemoryBanks::Base &bank);
        void memoryBankKey(const MemoryBanks::Base &bank, char *key, size_t size) const;
        void loadMemoryBanks();
        void saveMemoryBanks();

        void shortAddress(uint8_t address) { _shortAddress = address; }
        void longAddress(uint32_t address) { _longAddress = address & 0xFFFFFF; }
        void groups(uint16_t groups) { _groups = groups; }
        void generateLongAddress();

      public:
        /** No short address assigned (MASK). */
        static constexpr uint8_t DALI_SHORT_ADDRESS_NONE = 0xFF;
        /** No long address (MASK). Not a valid random address. */
        static constexpr uint32_t DALI_LONG_ADDRESS_NONE = 0xFFFFFF;
        /** No device type enabled. */
        static constexpr uint8_t DEVICE_TYPE_NONE = 0xFF;

        explicit Slave(DataLinkLayer::Base &dll);

        /** Attaches a device type. Call before init(). false if DALI_MAX_DEVICE_TYPES is reached or the type exists. */
        bool addDeviceType(DeviceTypes::Base &deviceType);

        /**
         * Bus unit (physical device) this slave belongs to, shown in memory bank 0 (IEC 62386-102 9.10.7).
         * index: index of this slave in the bus unit (0 to info.controlGearUnits - 1), also used for the storage keys.
         * Call before init(). info must outlive the slave.
         */
        void busUnit(const BusUnitInfo &info, uint8_t index) { _bank0.busUnit(info, index); }

        /** Attaches a memory bank (number 1-255). Call before init(). false if DALI_MAX_MEMORY_BANKS is reached or the number exists. */
        bool addMemoryBank(MemoryBanks::Base &bank);
        /** Memory bank with this number (0 = built-in bank 0), nullptr if not implemented. */
        MemoryBanks::Base *memoryBank(uint8_t number);

        /** Non-volatile storage for memory banks. Optional, call before init(). One storage can be used by all slaves. */
        void storage(Storage::Base &storage) { _storage = &storage; }
        /** Saves unsaved changes now, e.g. before a planned restart. */
        void flush();

        /** Registers the slave with the DataLinkLayer, generates a new random long address and sets the power on level. Call once after dll.init(). */
        void init();
        /** Slave specific processing: ends the initialisation state after 15 min, calls process() of the outputs of all device types. dll.process() must be called separately (once per bus). */
        void process();

        uint8_t shortAddress() const { return _shortAddress; }

        uint32_t longAddress() const { return _longAddress; }

        uint16_t groups() const { return _groups; }

        InitialisationState initialisationState() const { return _initialisationState; }
        uint32_t searchAddress() const { return _searchAddress; }

        uint8_t actualLevel() const { return _actualLevel; }
        uint8_t minLevel() const { return _minLevel; }
        uint8_t maxLevel() const { return _maxLevel; }

        uint8_t dtr0() const { return _dtr0; }
        uint8_t dtr1() const { return _dtr1; }
        uint8_t dtr2() const { return _dtr2; }

        bool writeEnabled() const { return _writeEnabled; }
    };
}; // namespace Dali
