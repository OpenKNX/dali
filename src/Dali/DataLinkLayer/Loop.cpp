#include "Dali/DataLinkLayer/Loop.h"

namespace Dali
{
    namespace DataLinkLayer
    {
        bool Loop::transmitFrame(Frame frame)
        {
            if (frame.size == 0 || frame.size > 32) return false;

            frame.timestamp = micros();

            // answers to the forward frame that is delivered right now
            if (_answers.collect(frame)) return true;

            _queue.push_back(frame);
            return true;
        }

        void Loop::process()
        {
            while (!_queue.empty())
            {
                Frame frame = _queue.front();
                _queue.pop_front();

                // backward frame outside of a slot: deliver as it is
                if (frame.flags & DALI_FRAME_BACKWARD)
                {
                    deliver(frame);
                    continue;
                }

                frame.flags |= DALI_FRAME_FORWARD;

                _answers.begin();
                deliver(frame);
                Frame answer;
                if (_answers.end(frame, answer))
                {
                    answer.timestamp = micros();
                    if (answer.flags & DALI_FRAME_CORRUPTED)
                    {
                        // what the receivers see: a corrupted frame without data
                        answer.flags = DALI_FRAME_BACKWARD | DALI_FRAME_ERROR | DALI_FRAME_COLLISION;
                        answer.data = 0;
                        answer.size = 0;
                    }
                    deliver(answer);
                }
            }
        }

        void Loop::deliver(const Frame &frame)
        {
            _log.push_back(frame);
            notifyMonitors(frame);
        }
    } // namespace DataLinkLayer
} // namespace Dali
