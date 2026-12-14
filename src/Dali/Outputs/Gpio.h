#pragma once
#include "Dali/Outputs/Base.h"
#ifdef DALI_ARCH_ESP32
#include "driver/gpio.h"

namespace Dali
{
    namespace Outputs
    {
        /** On/off output on a GPIO, e.g. for a relay. On if power > 0. */
        class Gpio : public Base
        {
            gpio_num_t _pin;
            bool _activeHigh;

          public:
            Gpio(gpio_num_t pin, bool activeHigh = true) : _pin(pin), _activeHigh(activeHigh) {}

            void init() override;
            void set(float power) override;
        };
    } // namespace Outputs
} // namespace Dali
#endif
