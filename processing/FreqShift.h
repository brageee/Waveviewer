#pragma once

#include "SampleProc.h"
#include <iostream>
#include <complex>

template<typename T>
class FreqShift : public SampleProc<T, T>
{
public:
    FreqShift(std::shared_ptr<SampleSource<T>> src, float shift);    
    void Work(void *input, void *output, size_t count, int64_t sampleid);
    void SetShift(float s );
    float GetShift() const { return shift; }
private:
    float shift = 0.0f;
    double normShift = 0.0;   // cycles per sample
    double _rate = 0.0;
};
