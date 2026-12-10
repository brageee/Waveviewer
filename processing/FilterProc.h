#pragma once

#include "SampleProc.h"
#include <iostream>
#include <complex>

#include <liquid/liquid.h> //Provides firfilt
 

template<typename T>
class FilterProc : public SampleProc<T, T>
{
public:
    FilterProc(std::shared_ptr<SampleSource<T>> src, FilterVars vars);    
    ~FilterProc();      
    void Work(void *input, void *output, size_t count, int64_t sampleid);
    void Reconfigure(FilterVars vars);
    //void UseProvidedTaps(std::vector<float> taps, int inputType); //0 = cplx input, 1 = real input
    //void UseProvidedTaps(std::vector<std::complex<float>> taps, int inputType); //0 = cplx input
private:
    void DestroyFilters();
    void InitComplexFilterFromBw();
    void InitComplexFilterFromTaps(std::vector<float> taps);
    void InitComplexFilterFromTaps(std::vector<std::complex<float>> taps);
    void InitRealFilterFromBw();
    void InitRealFilterFromTaps(std::vector<float> taps);
    float As = 60.0f; //stop band attenuation
    float cutoff = 0.0f;
    float centerFreq = 0.0f;    
    float sampleRate = 1.0f;
    firfilt_rrrf realFilter = nullptr;
    firfilt_cccf complexFilter = nullptr;
    firfilt_crcf complexFilterRealTaps = nullptr;
    bool complexTaps = true;

};
