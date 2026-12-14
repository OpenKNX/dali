#pragma once
#include <vector>
#include "Dali/Outputs/Base.h"

/** Output that records all values instead of driving hardware. */
class RecordingOutput : public Dali::Outputs::Base
{
  public:
    int initCount = 0;
    int processCount = 0;
    std::vector<float> values;

    void init() override { initCount++; }
    void set(float power) override { values.push_back(power); }
    void process() override { processCount++; }

    /** Last written value, -1 if nothing was written. */
    float last() const { return values.empty() ? -1.0f : values.back(); }
};
