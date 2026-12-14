#include "Dali/Outputs/Pwm.h"
#ifdef DALI_ARCH_ESP32

namespace Dali
{
    namespace Outputs
    {
        void Pwm::init()
        {
            ledc_timer_config_t timer = {};
            timer.speed_mode = LEDC_LOW_SPEED_MODE;
            timer.duty_resolution = RESOLUTION;
            timer.timer_num = _timer;
            timer.freq_hz = _frequency;
            timer.clk_cfg = LEDC_AUTO_CLK;
            ESP_ERROR_CHECK(ledc_timer_config(&timer));

            ledc_channel_config_t channel = {};
            channel.gpio_num = _pin;
            channel.speed_mode = LEDC_LOW_SPEED_MODE;
            channel.channel = _channel;
            channel.timer_sel = _timer;
            channel.duty = 0;
            ESP_ERROR_CHECK(ledc_channel_config(&channel));
        }

        void Pwm::set(float power)
        {
            if (power < 0.0f) power = 0.0f;
            if (power > 1.0f) power = 1.0f;
            const uint32_t duty = (uint32_t)(power * MAX_DUTY + 0.5f);
            ledc_set_duty(LEDC_LOW_SPEED_MODE, _channel, duty);
            ledc_update_duty(LEDC_LOW_SPEED_MODE, _channel);
        }
    } // namespace Outputs
} // namespace Dali
#endif
