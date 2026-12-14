#pragma once
#include <vector>
#include "Dali/Frame.h"
#include "Dali/Platform.h"

namespace Dali
{
    namespace DataLinkLayer
    {
        /**
         * Collects the backward frames (answers) that the logical units of this bus unit (slaves sharing one
         * data link layer) send while a forward frame is passed to the monitors, and merges them into one
         * backward frame (IEC 62386-101 9.6.2):
         * - no answer (NO):         no backward frame
         * - identical answers:      one valid backward frame
         * - different answers:      one frame flagged DALI_FRAME_CORRUPTED, to be transmitted as corrupted frame
         *                           (active state of 1300-2000 us, simulates overlapping backward frames)
         * Answering NO does not count as content, so a single answer next to NO is sent as it is.
         */
        class AnswerCollector
        {
            std::vector<Frame> _answers;
            bool _active = false;

          public:
            /** Starts collecting, call before the forward frame is passed to the monitors. */
            void begin()
            {
                _answers.clear();
                _active = true;
            }

            /** Takes a backward frame while collecting. false: not collected, send it as it is. */
            bool collect(const Frame &frame)
            {
                if (!_active || !(frame.flags & DALI_FRAME_BACKWARD)) return false;
                _answers.push_back(frame);
                return true;
            }

            /** Ends collecting. Returns true and the merged backward frame if there was at least one answer. */
            bool end(const Frame &forward, Frame &merged)
            {
                _active = false;
                if (_answers.empty()) return false;

                merged = Frame();
                merged.flags = DALI_FRAME_BACKWARD;
                merged.ref = forward.ref;
                merged.timestamp = _answers[0].timestamp;
                merged.data = _answers[0].data;
                merged.size = _answers[0].size;

                for (const Frame &answer : _answers)
                {
                    if (answer.data != merged.data || answer.size != merged.size)
                    {
                        merged.flags |= DALI_FRAME_CORRUPTED;
                        merged.data = 0;
                        merged.size = 8;
                        break;
                    }
                }

                _answers.clear();
                return true;
            }
        };
    } // namespace DataLinkLayer
} // namespace Dali
