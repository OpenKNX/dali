#pragma once
#include "Dali/Platform.h"

namespace Dali
{
    namespace Outputs
    {
        /**
         * Hardware output of a device type. The device type computes the power (dimming curve, switching thresholds),
         * the output only writes it to the hardware.
         */
        class Base
        {
          public:
            virtual ~Base() = default;

            /** Initialises the hardware. Called by the device type in Slave::init(). */
            virtual void init() = 0;

            /** Power 0.0 (off) to 1.0 (full). */
            virtual void set(float power) = 0;

            /** Cyclic processing (e.g. fading, monitoring). Called by Slave::process(). */
            virtual void process() {}
        };
    } // namespace Outputs
} // namespace Dali
