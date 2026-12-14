#pragma once
#include "Dali/Platform.h"
#ifdef DALI_ARCH_ESP32
#include "Dali/Transmitter/Base.h"
#include "Dali/defines.h"
#include "driver/rmt_tx.h"
#include "soc/soc_caps.h"

namespace Dali
{
    namespace Transmitter
    {
        class Rmt : public Base
        {
            rmt_channel_handle_t _channelHandle;
            rmt_tx_channel_config_t _channelConfig;
            rmt_transmit_config_t _transmitConfig;
            rmt_encoder_handle_t _copyEncoder;

          public:
            Rmt(DataLinkLayer::Hardware *dll, uint pin);
            void transmitFrame(Frame frame) override;
            void transmitCorrupted(unsigned long activeUs) override;
            void encode(Frame frame, rmt_symbol_word_t *symbols);
        };
    } // namespace Transmitter

} // namespace Dali
#endif