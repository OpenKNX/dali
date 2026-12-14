#pragma once
#include "Dali/Platform.h"
#include <functional>
#include <vector>

#include "Dali/Frame.h"

namespace Dali
{
    namespace DataLinkLayer
    {
        /**
         * Interface of a data link layer (one per bus). Master and slaves send through it
         * and receive all frames of the bus via registerMonitor().
         */
        class Base
        {
            std::vector<std::function<void(Frame)>> _callbackMonitors;

          protected:
            /** Passes a frame to all registered monitors. */
            void notifyMonitors(const Frame &frame)
            {
                for (std::function<void(Frame)> &callback : _callbackMonitors)
                    callback(frame);
            }

          public:
            virtual ~Base() = default;

            /** Enqueues a frame for sending. false if the frame is invalid. */
            virtual bool transmitFrame(Frame frame) = 0;
            /** Processes the queues and calls the monitors. Call it cyclically, once per bus. */
            virtual void process() = 0;
            /** true while frames are queued or the bus is in use. */
            virtual bool busy() = 0;

            /** Registers a callback that receives every frame of the bus. */
            void registerMonitor(std::function<void(Frame)> callback)
            {
                _callbackMonitors.push_back(callback);
            }
        };
    } // namespace DataLinkLayer
} // namespace Dali
