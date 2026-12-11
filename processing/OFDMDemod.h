#pragma once

#include "SampleProc.h"
#include <iostream>
#include <complex>
 
#include <fftw3.h> //provides fft plan
#include "Filter.h"
#include "Transformations.h"
#include "Structs.h"
#include "Utils.h"
#include "spline.h"

using namespace processing::utils;
template<typename T>
class OFDMDemod : public SampleProc<T, T>
{
public:
    OFDMDemod(std::shared_ptr<SampleSource<T>> src, OFDMDemodVars vars);    
    ~OFDMDemod();  
    std::unique_ptr<std::vector<T>> GetSamples(size_t start, size_t length) override;
    void Reconfigure(OFDMDemodVars vars);
    void Work(void *input, void *output, size_t count, int64_t sampleid) override;
    /** fftSize output samples per OFDM symbol; symbols are anchored at ofdmSymStartRef. */
    size_t Count() override;
private:
    void FreeFFT();
    float GetCarrierOffset(int numOFDMSymbols);
    float EstimateCarrierOffset(std::vector<std::complex<float>> input);
    void InitProc();

    int fftSize = 64;
    int cpLen = 16;
    int ofdmSymLen = 80;
    int64_t sampleReference = 0;
    int64_t ofdmSymStartRef = 0;
    bool cpBasedShift = false;
    bool initFreqShift = false;
    float initialFreqOffset = 0.0f; //radPerSample
    int numSymsToEstimateOffset = 0;
    float sampleRate = 1.0f;
    int numPilotCarriers = 0;
    std::vector<int> pilotCarrierIndices;
    bool pilotCarrierEq = false;
    int pilotEqBlockSymbols = 32;
    std::vector<float> pilotPhaseError;
    std::vector<DataPoint> interPoints;
    
    fftwf_plan plan = nullptr;
    fftwf_complex* fftIn = nullptr;
    fftwf_complex* fftOut = nullptr;
};
