#include "Dali/Outputs/Gpio.h"
#ifdef DALI_ARCH_ESP32

namespace Dali
{
    namespace Outputs
    {
        void Gpio::init()
        {
            gpio_config_t config = {};
            config.pin_bit_mask = 1ULL << _pin;
            config.mode = GPIO_MODE_OUTPUT;
            ESP_ERROR_CHECK(gpio_config(&config));
            set(0.0f);
        }

        void Gpio::set(float power)
        {
            const bool on = power > 0.0f;
            gpio_set_level(_pin, on == _activeHigh ? 1 : 0);
        }
    } // namespace Outputs
} // namespace Dali
#endif
