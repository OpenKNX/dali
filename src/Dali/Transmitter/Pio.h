#include "Dali/Frame.h"
#include "Dali/Pio/Manager.h"
#include "Dali/Transmitter/Base.h"

namespace Dali
{
    namespace Transmitter
    {
        class Pio : public Base
        {
            uint _sm;

          public:
            Pio(Dali::DataLinkLayer::Hardware *dll, uint pin);
            void transmitFrame(Frame frame) override;
            void transmitCorrupted(unsigned long activeUs) override;
        };
    } // namespace Transmitter
} // namespace Dali