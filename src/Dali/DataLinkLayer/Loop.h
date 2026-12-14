#pragma once
#include "Dali/Platform.h"
#include <deque>
#include <vector>

#include "Dali/DataLinkLayer/AnswerCollector.h"
#include "Dali/DataLinkLayer/Base.h"
#include "Dali/Frame.h"

namespace Dali
{
    namespace DataLinkLayer
    {
        /**
         * Data link layer without hardware: every sent frame is passed directly to all
         * registered monitors (master and slaves on this bus). No timing, no electrical behaviour.
         *
         * Each forward frame opens a slot. Backward frames sent while the forward frame is
         * delivered (answers of slaves) are collected and delivered after it:
         * - no answer:            nothing
         * - one or equal answers: one backward frame with the ref of the forward frame
         * - different answers:    one frame with DALI_FRAME_ERROR | DALI_FRAME_COLLISION (like a real bus)
         * The merging (AnswerCollector) is the same as in DataLinkLayer::Hardware.
         */
        class Loop : public Base
        {
            std::deque<Frame> _queue;
            AnswerCollector _answers;
            std::vector<Frame> _log;

            void deliver(const Frame &frame);

          public:
            bool transmitFrame(Frame frame) override;
            /** Delivers all queued frames (including the answers they cause). */
            void process() override;
            bool busy() override { return !_queue.empty(); }

            /** All frames delivered so far, in order. */
            const std::vector<Frame> &log() const { return _log; }
            void clearLog() { _log.clear(); }
        };
    } // namespace DataLinkLayer
} // namespace Dali
