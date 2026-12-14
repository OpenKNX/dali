#include "Dali/DeviceTypes/Dt6Led.h"
#include "Dali/Commands.h"
#include "Dali/Slave.h"

namespace Dali
{
    namespace DeviceTypes
    {
        using Cmd = ExtendedCommandDT6;

        void Dt6Led::init(Slave &slave)
        {
            _output.init();
            updateOutput(slave.actualLevel());
        }

        bool Dt6Led::isConfigCommand(uint8_t opcode) const
        {
            switch ((Cmd)opcode)
            {
                case Cmd::REFERENCE_SYSTEM_POWER:
                case Cmd::SELECT_DIMMING_CURVE:
                case Cmd::SET_FAST_FADE_TIME:
                    return true;
                default:
                    return false;
            }
        }

        void Dt6Led::handleCommand(Slave &slave, uint8_t opcode, Answer &answer)
        {
            switch ((Cmd)opcode)
            {
                case Cmd::REFERENCE_SYSTEM_POWER:
                    // not supported (QUERY FEATURES bit not set)
                    break;

                case Cmd::SELECT_DIMMING_CURVE:
                    if (slave.dtr0() <= DIMMING_CURVE_LINEAR)
                    {
                        _dimmingCurve = slave.dtr0();
                        updateOutput(slave.actualLevel());
                    }
                    break;

                case Cmd::SET_FAST_FADE_TIME:
                    // fast fade not supported: only 0 is accepted
                    if (slave.dtr0() == 0) _fastFadeTime = 0;
                    break;

                case Cmd::QUERY_CONTROL_GEAR_TYPE:
                    answer.set(_gearType);
                    break;

                case Cmd::QUERY_DIMMING_CURVE:
                    answer.set(_dimmingCurve);
                    break;

                case Cmd::QUERY_FEATURES:
                    answer.set(0x00);
                    break;

                case Cmd::QUERY_FAILURE_STATUS:
                    answer.set(0x00);
                    break;

                // No failure detection: all these are answered with NO (no backward frame).
                case Cmd::QUERY_LOAD_DECREASE:
                case Cmd::QUERY_LOAD_INCREASE:
                case Cmd::QUERY_THERMAL_SHUTDOWN:
                case Cmd::QUERY_THERMAL_OVERLOAD:
                case Cmd::QUERY_REFERENCE_RUNNING:
                case Cmd::QUERY_REFERENCE_MEASUREMENT_FAILED:
                    break;

                case Cmd::QUERY_FAST_FADE_TIME:
                    answer.set(_fastFadeTime);
                    break;

                case Cmd::QUERY_MIN_FAST_FADE_TIME:
                    answer.set(0);
                    break;

                case Cmd::QUERY_EXTENDED_VERSION_NUMBER:
                    answer.set(EXTENDED_VERSION);
                    break;

                default:
                    break;
            }
        }

        void Dt6Led::levelChanged(Slave &slave, uint8_t oldLevel, uint8_t newLevel)
        {
            updateOutput(newLevel);
        }

        void Dt6Led::reset(Slave &slave)
        {
            _dimmingCurve = DIMMING_CURVE_STANDARD;
            _fastFadeTime = 0;
        }

        void Dt6Led::updateOutput(uint8_t level)
        {
            _output.set(levelToPower(level, _dimmingCurve));
        }

        float Dt6Led::levelToPower(uint8_t level, uint8_t dimmingCurve)
        {
            if (level == 0) return 0.0f;
            if (level >= 254) return 1.0f;

            if (dimmingCurve == DIMMING_CURVE_LINEAR) return level / 254.0f;

            // Standard curve (IEC 62386-102): X(n) = 10^((n-1)/(253/3) - 1) %, 0.1 % at n=1, 100 % at n=254
            return powf(10.0f, ((level - 1) / (253.0f / 3.0f)) - 1.0f) / 100.0f;
        }
    } // namespace DeviceTypes
} // namespace Dali
