#pragma once
#include "Dali/DeviceTypes/Base.h"
#include "Dali/Outputs/Base.h"

namespace Dali
{
    namespace DeviceTypes
    {
        /**
         * DT6: LED modules (IEC 62386-207), mandatory commands only.
         * Not supported (reported in QUERY FEATURES = 0): reference system power, failure detection.
         * Fast fade time is not supported (QUERY MIN FAST FADE TIME = 0), there is no fading yet.
         */
        class Dt6Led : public Base
        {
            Outputs::Base &_output;

            /** QUERY CONTROL GEAR TYPE: bit 0 LED power supply integrated, 1 LED module integrated, 2 AC supply possible, 3 DC supply possible. */
            uint8_t _gearType;
            /** 0 = standard (logarithmic), 1 = linear. */
            uint8_t _dimmingCurve = 0;
            uint8_t _fastFadeTime = 0;

            void updateOutput(uint8_t level);

          public:
            static constexpr uint8_t TYPE = 6;
            static constexpr uint8_t EXTENDED_VERSION = 2; // IEC 62386-207 edition 2 (DALI-2)
            static constexpr uint8_t DIMMING_CURVE_STANDARD = 0;
            static constexpr uint8_t DIMMING_CURVE_LINEAR = 1;

            explicit Dt6Led(Outputs::Base &output, uint8_t gearType = 0x01) : _output(output), _gearType(gearType) {}

            uint8_t type() const override { return TYPE; }
            Outputs::Base *output() override { return &_output; }
            void init(Slave &slave) override;
            bool isConfigCommand(uint8_t opcode) const override;
            void handleCommand(Slave &slave, uint8_t opcode, Answer &answer) override;
            void levelChanged(Slave &slave, uint8_t oldLevel, uint8_t newLevel) override;
            void reset(Slave &slave) override;

            uint8_t dimmingCurve() const { return _dimmingCurve; }

            /** Power 0.0-1.0 for an arc power level with the given dimming curve. */
            static float levelToPower(uint8_t level, uint8_t dimmingCurve);
        };
    } // namespace DeviceTypes
} // namespace Dali
