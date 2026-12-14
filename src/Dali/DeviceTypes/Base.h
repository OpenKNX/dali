#pragma once
#include "Dali/Platform.h"
#include "Dali/Outputs/Base.h"

namespace Dali
{
    class Slave;

    namespace DeviceTypes
    {
        /** Answer of a query, sent as 8 bit backward frame. No answer = NO. */
        struct Answer
        {
            bool send = false;
            uint8_t value = 0;

            void set(uint8_t v)
            {
                send = true;
                value = v;
            }
            void yes() { set(0xFF); }
        };

        /**
         * Extension of a slave for one device type (IEC 62386-2xx).
         * Attach it with Slave::addDeviceType(). Objects are created statically and must outlive the slave.
         */
        class Base
        {
          public:
            virtual ~Base() = default;

            /** Device type number, e.g. 6 or 7. */
            virtual uint8_t type() const = 0;

            /** Hardware output of this device type, nullptr if none. Slave::process() calls its process(). */
            virtual Outputs::Base *output() { return nullptr; }

            /** Called by Slave::init(). */
            virtual void init(Slave &slave) {}

            /** Application extended configuration commands (224-254) must be received twice within 100 ms. */
            virtual bool isConfigCommand(uint8_t opcode) const { return false; }

            /**
             * Application extended command (224-255) after ENABLE DEVICE TYPE with this type.
             * Config commands are only passed after they were received twice.
             */
            virtual void handleCommand(Slave &slave, uint8_t opcode, Answer &answer) = 0;

            /** The arc power level of the slave changed (0 = off). */
            virtual void levelChanged(Slave &slave, uint8_t oldLevel, uint8_t newLevel) {}

            /** RESET (32) was received. Called before the level is set to the reset value. */
            virtual void reset(Slave &slave) {}
        };
    } // namespace DeviceTypes
} // namespace Dali
