#include "Dali/Platform.h"
#ifdef DALI_ARCH_ESP32
#include "Dali/Transmitter/Rmt.h"
#include "Dali/Receiver/Rmt.h"

namespace Dali
{
    namespace Transmitter
    {
        Rmt::Rmt(DataLinkLayer::Hardware *dll, uint pin) : Base(dll, pin)
        {
            _channelConfig = {
                .gpio_num = (gpio_num_t)_pin,
                .clk_src = RMT_CLK_SRC_DEFAULT,
                .resolution_hz = 1000000, // 1 MHz resolution (1 microsecond per tick)
                .mem_block_symbols = SOC_RMT_MEM_WORDS_PER_CHANNEL,
                .trans_queue_depth = 4,
                .flags = {
                    .invert_out = false,
                    .with_dma = false, // ESP32 does not support DMA
                }};

            _transmitConfig = (rmt_transmit_config_t){.loop_count = 0};

            ESP_ERROR_CHECK(rmt_new_tx_channel(&_channelConfig, &_channelHandle));
            ESP_ERROR_CHECK(rmt_enable(_channelHandle));

            // Copy-Encoder einmalig anlegen und wiederverwenden — vorher pro Frame neu
            // erzeugt, ohne rmt_del_encoder = ~32 B Heap-Leak je gesendetem Telegramm.
            rmt_copy_encoder_config_t copy_encoder_config = {};
            ESP_ERROR_CHECK(rmt_new_copy_encoder(&copy_encoder_config, &_copyEncoder));
        }

        void Rmt::transmitFrame(Frame frame)
        {
            // Manchester-codierte Symbole erstellen
            size_t fullbits = frame.size + 1 + 2;
            rmt_symbol_word_t symbols[fullbits]; // 1 Startbit + 16 Bits * 2 Symbole + 2 Stopbits
            encode(frame, symbols);

            // Symbole senden — nutzt den im Konstruktor erzeugten Copy-Encoder
            ESP_ERROR_CHECK(rmt_transmit(_channelHandle, _copyEncoder, symbols, sizeof(symbols), &_transmitConfig));

            transmitting(true);
        }

        void Rmt::transmitCorrupted(unsigned long activeUs)
        {
            // one long active pulse (level 1 = bus active, like the start bit), then idle for 2 TE
            rmt_symbol_word_t symbols[1];
            symbols[0].level0 = 1;
            symbols[0].duration0 = activeUs; // 1 tick = 1 us
            symbols[0].level1 = 0;
            symbols[0].duration1 = DALI_TE_TO_RMT(DALI_TE) * 2;
            ESP_ERROR_CHECK(rmt_transmit(_channelHandle, _copyEncoder, symbols, sizeof(symbols), &_transmitConfig));

            transmitting(true);
        }

        void Rmt::encode(Frame frame, rmt_symbol_word_t *symbols)
        {
            int bit_count = 0;

            // Start bit (always HIGH for 1 TE)
            symbols[bit_count++] = DALI_SYMBOL_ONE;

            // Encode 16-bit command using Manchester encoding
            for (int i = frame.size - 1; i >= 0; i--)
            {
                // Extract bit value
                int bit = (frame.data >> i) & 0x01;

                // Manchester encoding: Each bit is represented by 2 symbols
                symbols[bit_count++] = bit ? DALI_SYMBOL_ONE : DALI_SYMBOL_ZERO;
            }

            // Stop condition (2 LOW bits for 2 TE)
            symbols[bit_count++] = DALI_SYMBOL_STOP;
            symbols[bit_count++] = DALI_SYMBOL_STOP;
        }
    } // namespace Transmitter

} // namespace Dali
#endif