#pragma once
#include "Dali/Platform.h"
#include "Dali/Frame.h"
#include "DataLinkLayer.h"

namespace Dali
{
    /**
     * A DALI slave (control gear) on a bus.
     * The DataLinkLayer is not owned by the slave. Pass the same instance to
     * several slaves so that they share one bus.
     */
    class Slave
    {
        DataLinkLayer &_dll;

        /** Short address 0-63, DALI_SHORT_ADDRESS_NONE (0xFF) if not assigned. */
        uint8_t _shortAddress = DALI_SHORT_ADDRESS_NONE;
        /** Long (random) address, 24 bit used (0x000000-0xFFFFFE). */
        uint32_t _longAddress = DALI_LONG_ADDRESS_NONE;
        /** Group membership, bit n = group n (0-15). */
        uint16_t _groups = 0;

        void receivedFrame(Frame frame);
        /** Checks the address byte of a forward frame. true: frame is for this slave, false: ignore it. */
        bool isAddressed(const Frame &frame) const;


        void shortAddress(uint8_t address) { _shortAddress = address; }
        void longAddress(uint32_t address) { _longAddress = address & 0xFFFFFF; }
        void groups(uint16_t groups) { _groups = groups; }
        void generateLongAddress();

      public:
        /** No short address assigned (MASK). */
        static constexpr uint8_t DALI_SHORT_ADDRESS_NONE = 0xFF;
        /** No long address (MASK). Not a valid random address. */
        static constexpr uint32_t DALI_LONG_ADDRESS_NONE = 0xFFFFFF;

        explicit Slave(DataLinkLayer &dll);

        /** Registers the slave with the DataLinkLayer and generates a new random long address. Call once after dll.init(). */
        void init();
        /** Slave specific processing. dll.process() must be called separately (once per bus). */
        void process();

        uint8_t shortAddress() const { return _shortAddress; }

        uint32_t longAddress() const { return _longAddress; }

        uint16_t groups() const { return _groups; }
    };
}; // namespace Dali
