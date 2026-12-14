#pragma once
#include <cstdint>

// Host implementation of the platform functions declared in Dali/Platform.h (DALI_ARCH_HOST).

namespace TestClock
{
    /** Sets the clock. micros() returns this value and then advances by 1 us. */
    void set(unsigned long us);
    /** Advances the clock, e.g. to let a send-twice window or a response timeout expire. */
    void advance(unsigned long us);
    /** Current value without advancing. */
    unsigned long peek();
} // namespace TestClock

namespace TestRandom
{
    /** Makes daliRandom32() deterministic. */
    void seed(uint32_t seed);
} // namespace TestRandom
