#include "Dali/Platform.h"
#ifdef DALI_ARCH_ESP32
#include "Dali/Receiver/Rmt.h"
#ifndef ARDUINO
#include "driver/gpio.h"
#include "esp_log.h"
#endif
namespace Dali
{
    namespace Receiver
    {
        Rmt::Rmt(DataLinkLayer::Hardware *dll, uint pin, int taskCore) : Base(dll, pin)
        {
            // digitalWrite(8, HIGH);
            sprintf(_taskName, "%s%d", "dalirmtrx", pin);
            _channelConfig = (rmt_rx_channel_config_t){
                .gpio_num = (gpio_num_t)pin,
                .clk_src = RMT_CLK_SRC_DEFAULT,
                .resolution_hz = DALI_RMT_RESOLUTION_HZ,
                // One memory block of the chip (ESP32: 64, ESP32-H2/S3/C6: 48). A frame (32 bit + start + 2 stop) needs max. 35 symbols.
                .mem_block_symbols = SOC_RMT_MEM_WORDS_PER_CHANNEL,
                //.intr_priority = 2
            };

            _receiveConfig = (rmt_receive_config_t){
                .signal_range_min_ns = 2000,
                .signal_range_max_ns = (uint32_t)(DALI_TE * 4 * 1000)};

            rmt_rx_event_callbacks_t callback = {
                .on_recv_done = Rmt::callback,
            };

            _queueHandle = xQueueCreate(1, sizeof(rmt_rx_done_event_data_t));

            // Pin the RX-task to APP_CPU (core 1) with elevated priority.
            // Default xTaskCreate places at idle priority on an unpinned core,
            // where WiFi/lwIP/Arduino-loop preempt it. Missed re-arm of
            // rmt_receive() during the ~1.7-18 ms backward-frame window then
            // truncates incoming frames (reported as bits=6/7/0 by the gateway
            // daliMonitor). Pinning to core 1 isolates from WiFi (core 0);
            // priority 10 keeps the loopTask (prio 1) from blocking us.
            // DALI_TASK_CORE_AUTO: core 1 on dual-core chips, no affinity on single-core chips (e.g. ESP32-H2).
            BaseType_t core = tskNO_AFFINITY;
            if (taskCore == DALI_TASK_CORE_AUTO)
            {
                if (portNUM_PROCESSORS > 1) core = 1;
            }
            else if (taskCore >= 0 && taskCore < portNUM_PROCESSORS)
            {
                core = taskCore;
            }
            else
            {
                DALI_LOGW("invalid RX task core %d, using no affinity", taskCore);
            }
            xTaskCreatePinnedToCore(Rmt::task, _taskName, 4096, this, 10, &_taskHandle, core);
            ESP_ERROR_CHECK(rmt_new_rx_channel(&_channelConfig, &_channelHandle));
            ESP_ERROR_CHECK(rmt_rx_register_event_callbacks(_channelHandle, &callback, _queueHandle));
            ESP_ERROR_CHECK(rmt_enable(_channelHandle));

            // Start receiving
#ifdef ARDUINO
            pinMode(pin, INPUT_PULLUP);
            rmt_receive(_channelHandle, _symbols, sizeof(_symbols), &_receiveConfig);
            attachInterruptArg(pin, Rmt::interrupt, this, CHANGE);
#else
            ESP_ERROR_CHECK(gpio_set_pull_mode((gpio_num_t)pin, GPIO_PULLUP_ONLY));
            rmt_receive(_channelHandle, _symbols, sizeof(_symbols), &_receiveConfig);
            // The ISR service is shared: it is already installed if a second bus or another component uses it.
            esp_err_t err = gpio_install_isr_service(0);
            if (err != ESP_ERR_INVALID_STATE) ESP_ERROR_CHECK(err);
            ESP_ERROR_CHECK(gpio_set_intr_type((gpio_num_t)pin, GPIO_INTR_ANYEDGE));
            ESP_ERROR_CHECK(gpio_isr_handler_add((gpio_num_t)pin, Rmt::interrupt, this));
            ESP_ERROR_CHECK(gpio_intr_enable((gpio_num_t)pin));
#endif
        }

        bool Rmt::callback(rmt_channel_handle_t channel, const rmt_rx_done_event_data_t *edata, void *user_data)
        {

            BaseType_t high_task_wakeup = pdFALSE;
            QueueHandle_t _queueHandle = (QueueHandle_t)user_data;
            xQueueSendFromISR(_queueHandle, edata, &high_task_wakeup);
            return high_task_wakeup == pdTRUE;
        }

        void Rmt::interrupt(void *pvParameters)
        {
            Rmt *receiver = static_cast<Rmt *>(pvParameters);
            // digitalWrite(8, LOW);
            // Serial.println("I2");
            receiver->startReceiving();
        }

        QueueHandle_t Rmt::getQueueHandle()
        {
            return _queueHandle;
        }

        void Rmt::task(void *pvParameters)
        {
            Rmt *receiver = static_cast<Rmt *>(pvParameters);
            rmt_rx_done_event_data_t data;

            while (true)
            {
                if (xQueueReceive(receiver->getQueueHandle(), &data, portMAX_DELAY) == pdPASS)
                {
                    receiver->stopReceiving(data);
                }
                vTaskDelay(1);
            }
        }

        void Rmt::stopReceiving(rmt_rx_done_event_data_t data)
        {
            // restart receiving
            rmt_receive(_channelHandle, _symbols, sizeof(_symbols), &_receiveConfig);

            Frame frame;

            bool error = false;
            size_t counter = 0;

            for (int i = 0; i < data.num_symbols; i++)
            {
                size_t highs = round((float)data.received_symbols[i].duration0 / 417);
                size_t lows = round((float)data.received_symbols[i].duration1 / 417);

                // special for bit (stop bits)
                if (data.received_symbols[i].duration1 == 0) lows = 1;

                // start bit must be 1
                if (i == 0 && highs != 1) error = true;

                // menchester coding allows only 1 or 2 halbits are same
                if (highs < 1 || highs > 2) error = true;
                if (lows < 1 || lows > 2) error = true;

                // skip on error
                if (error)
                {
                    DALI_LOGW("Rx<%u>: invalid frame (halfbit %u)", _pin, (unsigned)counter);
                    for (size_t i = 0; i < data.num_symbols; i++)
                    {
                        DALI_LOGD(" - %u: %u (%u) %u (%u)", (unsigned)i, (unsigned)data.received_symbols[i].duration0, (unsigned)data.received_symbols[i].level0, (unsigned)data.received_symbols[i].duration1, (unsigned)data.received_symbols[i].level1);
                    }
                    break;
                }

                for (int j = 0; j < highs; j++)
                {
                    if (counter > 1 && counter % 2)
                    {
                        frame.size++;
                        frame.data <<= 1;
                    }
                    counter++;
                }

                for (int j = 0; j < lows; j++)
                {
                    if (counter > 1 && counter % 2)
                    {
                        frame.size++;
                        frame.data <<= 1;
                        frame.data |= 1;
                    }
                    counter++;
                }
            }

            if (error)
            {
                frame.size = 0;
                frame.data = 0;
                frame.flags = DALI_FRAME_ERROR;
            }
            // digitalWrite(8, LOW);
            // Serial.printf("Rx<%u>: %u: Frame done\n", pin(), micros());
            _lastTime = micros();
            receivedFrame(frame);
        }

    } // namespace Receiver

} // namespace Dali
#endif