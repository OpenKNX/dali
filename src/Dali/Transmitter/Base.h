#pragma once
#include "Dali/Frame.h"
#include "Dali/defines.h"
#include "Dali/Platform.h"

namespace Dali
{
    namespace DataLinkLayer { class Hardware; }

    namespace Transmitter
    {
        class Base
        {
            friend class DataLinkLayer::Hardware;

          protected:
            uint _pin;
            bool _transmitting = false;
            unsigned long _lastTime = 0;
            DataLinkLayer::Hardware *_dll;

          public:
            Base(DataLinkLayer::Hardware *dll, uint pin) : _pin(pin), _dll(dll) {}
            virtual void transmitFrame(Frame frame) = 0;
            /** Corrupted backward frame: active state (bus low) for activeUs, then idle (IEC 62386-101 9.6.2). */
            virtual void transmitCorrupted(unsigned long activeUs) = 0;
            virtual void process();
            bool transmitting();
            void transmitting(bool transmitting);
            void expireTransmitting();
            uint pin() { return _pin; };
        };
    } // namespace Transmitter

} // namespace Dali