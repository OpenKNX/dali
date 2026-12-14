#pragma once
#include "Dali/Outputs/Base.h"
#ifdef DALI_ARCH_ESP32
#include "driver/ledc.h"

namespace Dali
{
    namespace Outputs
    {
        /** PWM output via LEDC, e.g. for a LED. Each output needs its own channel, outputs may share a timer. */
        class Pwm : public Base
        {
            gpio_num_t _pin;
            ledc_channel_t _channel;
            ledc_timer_t _timer;
            uint32_t _frequency;

            static constexpr ledc_timer_bit_t RESOLUTION = LEDC_TIMER_13_BIT;
            static constexpr uint32_t MAX_DUTY = (1u << 13) - 1;

          public:
            Pwm(gpio_num_t pin, ledc_channel_t channel, ledc_timer_t timer = LEDC_TIMER_0, uint32_t frequency = 1000)
                : _pin(pin), _channel(channel), _timer(timer), _frequency(frequency) {}

            void init() override;
            void set(float power) override;
        };
    } // namespace Outputs
} // namespace Dali
#endif
