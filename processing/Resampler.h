#pragma once

#include "SampleProc.h"
#include "ArbResampler.h"
#include <iostream>
#include <complex>

/**
 * Arbitrary-rate resampler block. Stateless: every requested output range is
 * computed from the input around it (see processing::ArbResampler), so the
 * result is the same no matter where the view starts.
 */
template<typename T>
class Resampler : public SampleProc<T, T>
{
public:
    Resampler(std::shared_ptr<SampleSource<T>> src, float _or, float ir, float as);
    ~Resampler();
    std::unique_ptr<std::vector<T>> GetSamples(size_t start, size_t length) override;
    void SetOutputRate(float r);
    void Work(void *input, void *output, size_t count, int64_t sampleid) override;
    size_t Count() override { return resampler.OutputCount(this->src->Count()); }
    double Rate() override { return outputRate; }
private:
    double outputRate;
    double inputRate;
    float As = 60.0f; //stop band attenuation
    processing::ArbResampler resampler;
};
