#pragma once
#include "Dali/DeviceTypes/Base.h"
#include "Dali/Outputs/Base.h"

namespace Dali
{
    namespace DeviceTypes
    {
        /**
         * DT7: switching function, e.g. relay (IEC 62386-208), mandatory commands only.
         * The output is switched by thresholds on the arc power level.
         * Not supported (QUERY FEATURES = 0): reference system power, load error detection.
         */
        class Dt7Switching : public Base
        {
            Outputs::Base &_output;

            /** 0xFF (MASK) = threshold not used. */
            uint8_t _upSwitchOnThreshold = 0x01;
            uint8_t _upSwitchOffThreshold = 0xFF;
            uint8_t _downSwitchOnThreshold = 0xFF;
            uint8_t _downSwitchOffThreshold = 0x00;
            uint8_t _errorHoldOffTime = 0x00;
            uint8_t _gearType;

            bool _on = false;

            void switchOutput(bool on);

          public:
            static constexpr uint8_t TYPE = 7;
            static constexpr uint8_t EXTENDED_VERSION = 1; // IEC 62386-208 edition 1
            static constexpr uint8_t MASK = 0xFF;

            explicit Dt7Switching(Outputs::Base &output, uint8_t gearType = 0x00) : _output(output), _gearType(gearType) {}

            uint8_t type() const override { return TYPE; }
            Outputs::Base *output() override { return &_output; }
            void init(Slave &slave) override;
            bool isConfigCommand(uint8_t opcode) const override;
            void handleCommand(Slave &slave, uint8_t opcode, Answer &answer) override;
            void levelChanged(Slave &slave, uint8_t oldLevel, uint8_t newLevel) override;
            void reset(Slave &slave) override;

            bool on() const { return _on; }

            /** New switch state for a level change. Returns the current state if no threshold is crossed. */
            bool evaluate(uint8_t oldLevel, uint8_t newLevel) const;
        };
    } // namespace DeviceTypes
} // namespace Dali
