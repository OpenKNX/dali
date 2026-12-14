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
            if (_inSlot && (frame.flags & DALI_FRAME_BACKWARD))
            {
                _slotAnswers.push_back(frame);
                return true;
            }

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

                _inSlot = true;
                _slotAnswers.clear();
                deliver(frame);
                _inSlot = false;

                deliverAnswers(frame);
            }
        }

        void Loop::deliverAnswers(const Frame &forward)
        {
            if (_slotAnswers.empty()) return;

            Frame answer;
            answer.flags = DALI_FRAME_BACKWARD;
            answer.ref = forward.ref;
            answer.timestamp = micros();

            bool equal = true;
            for (const Frame &a : _slotAnswers)
                if (a.data != _slotAnswers[0].data || a.size != _slotAnswers[0].size) equal = false;

            if (equal)
            {
                answer.data = _slotAnswers[0].data;
                answer.size = _slotAnswers[0].size;
            }
            else
            {
                // like the hardware data link layer: collision without data
                answer.flags |= DALI_FRAME_ERROR | DALI_FRAME_COLLISION;
                answer.data = 0;
                answer.size = 0;
            }

            _slotAnswers.clear();
            deliver(answer);
        }

        void Loop::deliver(const Frame &frame)
        {
            _log.push_back(frame);
            notifyMonitors(frame);
        }
    } // namespace DataLinkLayer
} // namespace Dali
