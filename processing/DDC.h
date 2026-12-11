#pragma once

#include "SampleProc.h"
#include "ArbResampler.h"
#include <iostream>
#include <complex>

#include <liquid/liquid.h> //Provides filter design and firfilt

/**
 * Digital down converter: mix by +center (same sign convention as FreqShift;
 * phase from the absolute sample index), low-pass filter, then resample to
 * the output rate. Every request is
 * computed from scratch from the input around it, so results do not depend on
 * where the view starts.
 */
template<typename T>
class DDCProc : public SampleProc<T, T>
{
public:
    DDCProc(std::shared_ptr<SampleSource<T>> src, float c, float _r, float _cutoff, float _as);
    ~DDCProc();
    std::unique_ptr<std::vector<T>> GetSamples(size_t start, size_t length) override;
    void Reconfigure(float c, float _r, float _cutoff, float as);
    void Work(void *input, void *output, size_t count, int64_t sampleid) override;
    size_t Count() override { return resampler.OutputCount(this->src->Count()); }
    double Rate() override { return outputRate; }
private:
    void Init();
    void DestroyFilter();
    double outputRate = 0.0;
    double inputRate = 1.0;
    float As = 60.0f; //stop band attenuation
    float cutoff = 0.0f;
    float center = 0.0f;
    double normShift = 0.0;
    unsigned int filterLen = 1;
    firfilt_rrrf realFilter = nullptr;
    firfilt_crcf complexFilter = nullptr;
    processing::ArbResampler resampler;
};
