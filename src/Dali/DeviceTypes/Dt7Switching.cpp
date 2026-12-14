#include "Dali/DeviceTypes/Dt7Switching.h"
#include "Dali/Commands.h"
#include "Dali/Slave.h"

namespace Dali
{
    namespace DeviceTypes
    {
        using Cmd = ExtendedCommandDT7;

        void Dt7Switching::init(Slave &slave)
        {
            _output.init();
            // Startup: treat as rising from 0 to the actual level
            _on = false;
            switchOutput(evaluate(0, slave.actualLevel()));
        }

        bool Dt7Switching::isConfigCommand(uint8_t opcode) const
        {
            return opcode >= (uint8_t)Cmd::REFERENCE_SYSTEM_POWER && opcode <= (uint8_t)Cmd::STORE_DTR_AS_ERROR_HOLD_OFF_TIME;
        }

        void Dt7Switching::handleCommand(Slave &slave, uint8_t opcode, Answer &answer)
        {
            switch ((Cmd)opcode)
            {
                case Cmd::REFERENCE_SYSTEM_POWER:
                    // not supported (QUERY FEATURES bit not set)
                    break;

                case Cmd::STORE_DTR_AS_UP_SWITCH_ON_THRESHOLD:
                    _upSwitchOnThreshold = slave.dtr0();
                    break;
                case Cmd::STORE_DTR_AS_UP_SWITCH_OFF_THRESHOLD:
                    _upSwitchOffThreshold = slave.dtr0();
                    break;
                case Cmd::STORE_DTR_AS_DOWN_SWITCH_ON_THRESHOLD:
                    _downSwitchOnThreshold = slave.dtr0();
                    break;
                case Cmd::STORE_DTR_AS_DOWN_SWITCH_OFF_THRESHOLD:
                    _downSwitchOffThreshold = slave.dtr0();
                    break;
                case Cmd::STORE_DTR_AS_ERROR_HOLD_OFF_TIME:
                    _errorHoldOffTime = slave.dtr0();
                    break;

                case Cmd::QUERY_FEATURES:
                    answer.set(0x00);
                    break;

                case Cmd::QUERY_SWITCH_STATUS:
                    // TODO: check bit layout against IEC 62386-208. No load error detection: no error bits set.
                    answer.set(0x00);
                    break;

                case Cmd::QUERY_UP_SWITCH_ON_THRESHOLD:
                    answer.set(_upSwitchOnThreshold);
                    break;
                case Cmd::QUERY_UP_SWITCH_OFF_THRESHOLD:
                    answer.set(_upSwitchOffThreshold);
                    break;
                case Cmd::QUERY_DOWN_SWITCH_ON_THRESHOLD:
                    answer.set(_downSwitchOnThreshold);
                    break;
                case Cmd::QUERY_DOWN_SWITCH_OFF_THRESHOLD:
                    answer.set(_downSwitchOffThreshold);
                    break;
                case Cmd::QUERY_ERROR_HOLD_OFF_TIME:
                    answer.set(_errorHoldOffTime);
                    break;

                case Cmd::QUERY_GEAR_TYPE:
                    answer.set(_gearType);
                    break;

                // no reference measurement: NO
                case Cmd::QUERY_REFERENCE_RUNNING:
                case Cmd::QUERY_REFERENCE_MEASUREMENT_FAILED:
                    break;

                case Cmd::QUERY_EXTENDED_VERSION_NUMBER:
                    answer.set(EXTENDED_VERSION);
                    break;

                default:
                    break;
            }
        }

        void Dt7Switching::levelChanged(Slave &slave, uint8_t oldLevel, uint8_t newLevel)
        {
            switchOutput(evaluate(oldLevel, newLevel));
        }

        void Dt7Switching::reset(Slave &slave)
        {
            _upSwitchOnThreshold = 0x01;
            _upSwitchOffThreshold = MASK;
            _downSwitchOnThreshold = MASK;
            _downSwitchOffThreshold = 0x00;
            _errorHoldOffTime = 0x00;
        }

        bool Dt7Switching::evaluate(uint8_t oldLevel, uint8_t newLevel) const
        {
            bool on = _on;

            if (newLevel > oldLevel)
            {
                // rising: switch-off threshold has priority over switch-on threshold
                if (_upSwitchOnThreshold != MASK && newLevel >= _upSwitchOnThreshold) on = true;
                if (_upSwitchOffThreshold != MASK && newLevel >= _upSwitchOffThreshold) on = false;
            }
            else if (newLevel < oldLevel)
            {
                // falling: switch-off threshold has priority over switch-on threshold
                if (_downSwitchOnThreshold != MASK && newLevel <= _downSwitchOnThreshold) on = true;
                if (_downSwitchOffThreshold != MASK && newLevel <= _downSwitchOffThreshold) on = false;
            }

            return on;
        }

        void Dt7Switching::switchOutput(bool on)
        {
            if (on == _on) return;
            _on = on;
            _output.set(on ? 1.0f : 0.0f);
        }
    } // namespace DeviceTypes
} // namespace Dali
