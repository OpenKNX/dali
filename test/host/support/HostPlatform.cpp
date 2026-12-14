#include "HostPlatform.h"
#include "Dali/Platform.h"
#include <random>

namespace
{
    unsigned long now = 1000000;
    std::mt19937 rng(1);
} // namespace

namespace TestClock
{
    void set(unsigned long us) { now = us; }
    void advance(unsigned long us) { now += us; }
    unsigned long peek() { return now; }
} // namespace TestClock

namespace TestRandom
{
    void seed(uint32_t seed) { rng.seed(seed); }
} // namespace TestRandom

// Every call advances the clock by 1 us, so consecutive calls never return the same value.
unsigned long micros() { return now++; }
unsigned long millis() { return (now++) / 1000; }

uint32_t daliRandom32() { return (uint32_t)rng(); }
