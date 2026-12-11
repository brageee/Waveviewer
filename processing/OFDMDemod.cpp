#include "OFDMDemod.h"

#include <algorithm>
#include <cmath>

template <typename T>
OFDMDemod<T>::OFDMDemod(std::shared_ptr<SampleSource<T>> src, OFDMDemodVars vars)
{
   
}

template <typename T>
void OFDMDemod<T>::FreeFFT()
{
    if (plan)   { fftwf_destroy_plan(plan); plan = nullptr; }
    if (fftIn)  { fftwf_free(fftIn);  fftIn = nullptr; }
    if (fftOut) { fftwf_free(fftOut); fftOut = nullptr; }
}

template <typename T>
void OFDMDemod<T>::InitProc()
{
    FreeFFT();
    fftIn = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
    fftOut = (fftwf_complex*) fftwf_malloc(fftSize * sizeof(fftwf_complex));
    plan = fftwf_plan_dft_1d(fftSize, fftIn, fftOut, FFTW_FORWARD, FFTW_ESTIMATE);

    //Estimate freq offset (can only correct up to carrier-spacing/2)
    initialFreqOffset = 0.0f;
    if(initFreqShift)
        initialFreqOffset = GetCarrierOffset(numSymsToEstimateOffset);
}

template <typename T>
void OFDMDemod<T>::Reconfigure(OFDMDemodVars vars)
{
}

template <>
void OFDMDemod<std::complex<float>>::Reconfigure(OFDMDemodVars vars)
{
    fftSize = std::max(2, vars.fftSize);
    fftSize += fftSize % 2; // FFT shift below assumes an even size
    cpLen = std::max(0, vars.cpLen);
    ofdmSymLen = fftSize+cpLen;
    sampleReference = vars.sampleReference;
    ofdmSymStartRef = sampleReference+vars.symStart;
    cpBasedShift = vars.cpBasedShift && cpLen > 0;
    initFreqShift = vars.initFreqShift;
    numSymsToEstimateOffset = vars.numSymsToEstimateOffset;
    pilotCarrierEq = vars.pilotCarrierEq;
    pilotEqBlockSymbols = std::max(1, vars.pilotEqBlockSymbols);

    // Keep only pilot indices that are real carriers, sorted and unique
    // (the spline interpolator needs strictly increasing x values).
    pilotCarrierIndices.clear();
    for (int idx : vars.pilotCarrierIndices)
        if (idx >= 0 && idx < fftSize)
            pilotCarrierIndices.push_back(idx);
    std::sort(pilotCarrierIndices.begin(), pilotCarrierIndices.end());
    pilotCarrierIndices.erase(std::unique(pilotCarrierIndices.begin(), pilotCarrierIndices.end()), pilotCarrierIndices.end());
    numPilotCarriers = static_cast<int>(pilotCarrierIndices.size());
    pilotPhaseError.assign(numPilotCarriers, 0.0f);
    interPoints.resize(numPilotCarriers);

    InitProc();
}

template <>
OFDMDemod<std::complex<float>>::OFDMDemod(std::shared_ptr<SampleSource<std::complex<float>>> src, OFDMDemodVars vars) : SampleProc(src)
{
    sampleRate = static_cast<float>(src->Rate());
    Reconfigure(vars);
}

template <typename T>
OFDMDemod<T>::~OFDMDemod()
{
    FreeFFT();
}

template <typename T>
size_t OFDMDemod<T>::Count()
{
    const int64_t srcCount = static_cast<int64_t>(this->src->Count());
    if (srcCount == 0)
        return 0;
    const int64_t q0 = FloorDiv(-ofdmSymStartRef, ofdmSymLen);
    const int64_t qLast = FloorDiv(srcCount - 1 - ofdmSymStartRef, ofdmSymLen);
    return static_cast<size_t>((qLast - q0 + 1) * fftSize);
}

template <typename T>
std::unique_ptr<std::vector<T>> OFDMDemod<T>::GetSamples(size_t start, size_t length)
{
    if (start + length > Count())
        return nullptr;
    auto dest = std::make_unique<std::vector<T>>(length, T(0));
    if (length == 0)
        return dest;

    // Output sample n belongs to OFDM symbol q = q0 + n / fftSize, which
    // starts at source index ofdmSymStartRef + q * ofdmSymLen.
    const int64_t q0 = FloorDiv(-ofdmSymStartRef, ofdmSymLen);
    const int64_t n0 = static_cast<int64_t>(start);
    const int64_t n1 = n0 + static_cast<int64_t>(length) - 1;
    const int64_t qa = q0 + n0 / fftSize;
    const int64_t qb = q0 + n1 / fftSize;
    const int64_t numSymbols = qb - qa + 1;
    if (!pilotCarrierEq)
    {
        // Every symbol demodulates on its own: one pass over the range.
        const int64_t srcStart = ofdmSymStartRef + qa * ofdmSymLen;
        auto samples = GetSamplesPadded(*this->src, srcStart, static_cast<size_t>(numSymbols * ofdmSymLen));
        std::vector<T> demod(static_cast<size_t>(numSymbols * fftSize));
        Work(samples.get(), &demod, samples->size(), srcStart);
        const int64_t offset = n0 - (qa - q0) * fftSize;
        std::copy(demod.begin() + offset, demod.begin() + offset + static_cast<int64_t>(length), dest->begin());
        return dest;
    }

    // Pilot equalisation averages over several symbols. To keep the result
    // independent of the view, symbols are grouped in fixed blocks of
    // pilotEqBlockSymbols counted from the symbol reference (q = 0), clipped
    // to the symbols that exist. Each block is demodulated whole and its own
    // estimate is applied to it.
    const int64_t qLast = q0 + static_cast<int64_t>(Count() / fftSize) - 1;
    const int64_t K = pilotEqBlockSymbols;
    for (int64_t b = FloorDiv(qa, K); b <= FloorDiv(qb, K); b++)
    {
        const int64_t bq0 = std::max(b * K, q0);
        const int64_t bq1 = std::min(b * K + K - 1, qLast);
        const int64_t bSyms = bq1 - bq0 + 1;
        const int64_t srcStart = ofdmSymStartRef + bq0 * ofdmSymLen;
        auto samples = GetSamplesPadded(*this->src, srcStart, static_cast<size_t>(bSyms * ofdmSymLen));
        std::vector<T> demod(static_cast<size_t>(bSyms * fftSize));
        Work(samples.get(), &demod, samples->size(), srcStart);

        // Copy the part of this block that falls inside [n0, n1].
        const int64_t blockN0 = (bq0 - q0) * fftSize;
        const int64_t from = std::max(n0, blockN0);
        const int64_t to = std::min(n1, blockN0 + bSyms * fftSize - 1);
        std::copy(demod.begin() + (from - blockN0), demod.begin() + (to - blockN0) + 1, dest->begin() + (from - n0));
    }
    return dest;
}

template <typename T>
float OFDMDemod<T>::GetCarrierOffset(int numOFDMSymbols)
{    
    const int64_t srcCount = static_cast<int64_t>(this->src->Count());
    if (sampleReference < 0 || sampleReference >= srcCount || numOFDMSymbols <= 0)
        return 0.0f;
    int64_t numGetSamples = static_cast<int64_t>(numOFDMSymbols) * ofdmSymLen;
    numGetSamples = std::min(numGetSamples, srcCount - sampleReference);
    if (numGetSamples < 2 * static_cast<int64_t>(fftSize))
        return 0.0f;
    auto samples = this->src->GetSamples(static_cast<size_t>(sampleReference), static_cast<size_t>(numGetSamples));
    if (samples == nullptr)
        return 0.0f;
    vcf samplesWindow(samples.get()->begin(), samples.get()->end());
    vcf transformedData;
    processing::transforms::autoCorrTD(samplesWindow, transformedData, fftSize);
    float freqError = EstimateCarrierOffset(transformedData);
    return freqError;
}

template <typename T>
float OFDMDemod<T>::EstimateCarrierOffset(std::vector<std::complex<float>> input)
{
    int numBlocks = input.size()/ofdmSymLen;
    if(numBlocks == 0) numBlocks = 1;
    vcf integratedBlock(ofdmSymLen);
    int remainingSamples = input.size();
    for (size_t i = 0; i < numBlocks; i++)
    {
        size_t tempLen = min(remainingSamples, ofdmSymLen);
        remainingSamples -= tempLen;
        for (size_t j = 0; j < tempLen; j++)
        {
            integratedBlock[j] += input[i*ofdmSymLen + j];
        }        
    }
    std::vector<float> integratedBlockMag(ofdmSymLen);
    for (size_t i = 0; i < ofdmSymLen; i++)
    {
        float re = integratedBlock[i].real()/static_cast<float>(numBlocks);
        float imag = integratedBlock[i].imag()/static_cast<float>(numBlocks);
        integratedBlockMag[i] = re*re + imag*imag;
    }
    std::vector<float> integratedBlockMagFiltered(ofdmSymLen);
    int filterLen = cpLen;
    if(filterLen < 3)
        filterLen = 3;
    vector<float> lowpassFilter(filterLen);
    lowpassFilter.assign(filterLen, 1.0f/static_cast<float>(filterLen));
    for (size_t i = 0; i < ofdmSymLen; i++)
    {
        for (size_t j = 0; j < filterLen; j++)
        {
            integratedBlockMagFiltered[i] += integratedBlockMag[(i+j)%ofdmSymLen] * lowpassFilter[j];
        }
    }
    int maxIndex = 0;
    float maxValue = 0.0f;
    float freqError;
    for (size_t i = 0; i < ofdmSymLen; i++)
    {
        if(integratedBlockMagFiltered[i]>maxValue)
        {
            maxValue = integratedBlockMagFiltered[i];
            maxIndex = i;
        }
    }
    freqError = arg(integratedBlock[maxIndex])/(2.0f*M_PI*static_cast<float>(fftSize));
    std::cout << "Estimated freq offset " << sampleRate*freqError << " at index " << maxIndex << std::endl;
    return freqError;
}



template <typename T>
void OFDMDemod<T>::Work(void* input, void* output, size_t count, int64_t sampleid)
{ 
}

template <>
void OFDMDemod<float>::Work(void* input, void* output, size_t count, int64_t sampleid)
{
    
}

template <>
void OFDMDemod<std::complex<float>>::Work(void* input, void* output, size_t count, int64_t sampleid)
{
    auto in = static_cast<std::vector<std::complex<float>>*>(input);
    auto out = static_cast<std::vector<std::complex<float>>*>(output);
    int numSymbols = static_cast<int>(count/ofdmSymLen);
    if (numSymbols <= 0)
        return;
    float carrierFreqErrorAvg = 0.0f;    
    auto samplesIter = in->begin();    
    vcf eqBuffer;
    std::vector<int> pilotSymCount(numPilotCarriers);
    if(pilotCarrierEq)
    {
        eqBuffer.resize(numSymbols*fftSize);
        for (size_t i = 0; i < numPilotCarriers; i++)
        {
            pilotPhaseError[i] = 0.0f;
        }        
    }
    for (size_t i = 0; i < numSymbols; i++)
    {
        vcf symT(samplesIter, samplesIter+ofdmSymLen);
        
        //Shift symbol based on freq offset estimate from constructor. The
        //phase follows from the absolute sample index, so a symbol demodulates
        //the same no matter which symbol the request started at.
        vcf sym(ofdmSymLen);
        double cycles = static_cast<double>(initialFreqOffset) * static_cast<double>(sampleid + static_cast<int64_t>(i) * ofdmSymLen);
        cycles -= std::floor(cycles);
        float prevPhase = static_cast<float>(2.0 * M_PI * cycles);
        processing::filter::FrequencyShiftTheta(symT, sym, 2*M_PI*initialFreqOffset, prevPhase);

        //Shift each symbol based on its CP      
        vcf shifted;
        if(cpBasedShift)
        {
            std::complex<float> cfoAcc {0,0};
            for (size_t j = 0; j < cpLen; j++)
            {
                cfoAcc += sym[j] * conj(sym[fftSize+j]);
            }
            std::complex<float> cfoAvg {cfoAcc.real()/cpLen,cfoAcc.imag()/cpLen};
            float radPerSample = arg(cfoAcc)/static_cast<float>(fftSize);
            float carrierFreqError = radPerSample / (2*M_PI);
            carrierFreqErrorAvg += carrierFreqError;
            float prevPhasePerSym = 0.0f; // per-symbol correction starts at the symbol start
            processing::filter::FrequencyShiftTheta(sym, shifted, radPerSample, prevPhasePerSym);            
        } else
            shifted = sym;
        
        //Remove CP and do demod
        vcf td(shifted.begin()+cpLen, shifted.end());
        vcf fd, fftShifted(fftSize);
        processing::transforms::fftCFCF(td, fd, fftSize, plan, fftIn, fftOut);  

        //FFT shift
        if(!pilotCarrierEq) 
        {
            //Normalize
            processing::transforms::Normalize(fd, fftSize);
            for (size_t j = 0; j < fftSize/2; j++)
            {
                out->at(i*fftSize+j) = fd[fftSize/2+j];
                out->at(i*fftSize+fftSize/2+j) = fd[j];
            }
        } else
        {
            processing::transforms::Normalize(fd, fftSize);
            for (size_t j = 0; j < fftSize/2; j++)
            {
                eqBuffer[i*fftSize+j] = fd[fftSize/2+j];
                eqBuffer[i*fftSize+fftSize/2+j] = fd[j];
            }
            //Find all pilot carrier errors
            std::vector<double> X(numPilotCarriers), Y(numPilotCarriers);
            for (size_t j = 0; j < numPilotCarriers; j++)
            {
                //Assume BPSK
                std::complex<float> pilot = eqBuffer[i*fftSize+pilotCarrierIndices[j]];                
                float arg = std::arg(pilot);                               
                if(arg>M_PI/2)
                    arg -= M_PI;
                if(arg<-M_PI/2)
                    arg += M_PI;                    
                
                //Dont use pilots right around -pi/2 or pi/2
                if(arg < 1.5f && arg > -1.5f)
                {
                    pilotPhaseError[j] += -arg;
                    pilotSymCount[j]++;
                }                    

            }                                                
        }    

        //Update iterator        
        samplesIter += ofdmSymLen;
    }        
    //std::cout << "CP freq error " << sampleRate*carrierFreqErrorAvg/static_cast<float>(numSymbols) << std::endl;
    //Block carrier recovery
    if(pilotCarrierEq)
    {
        std::vector<double> X, Y;
        bool refSet = false;
        float ref, diff;
        int slope = 0;
        bool through = false;
        for (size_t i = 0; i < numPilotCarriers; i++)
        {
            if(pilotSymCount[i]>numSymbols/4)
            {
                pilotPhaseError[i] /= pilotSymCount[i];
                //unwrap phase trajectory
                if(!refSet)
                {
                    ref = pilotPhaseError[i];
                    refSet = true;
                } else
                {
                    float t = pilotPhaseError[i];
                    if(((ref < 0 && t > 0) || (ref > 0 && t < 0)) && (abs(ref) > M_PI/4 && abs(t) > M_PI/4))
                    {
                        through = true;
                        diff = (M_PI/2-abs(ref))+(M_PI/2-abs(t));
                    } else
                        through = false;
                    if(!through)
                    {
                        slope = (ref < t) ? 1 : -1;
                        ref += slope*abs(ref-t);
                    } else
                    {
                        ref += slope*diff;
                    }
                }
                X.push_back(pilotCarrierIndices[i]);
                Y.push_back(ref);
            }
            
        }
        if (X.size() < 3)
        {
            // Not enough reliable pilots to fit a spline: output unequalized.
            std::copy(eqBuffer.begin(), eqBuffer.end(), out->begin());
            return;
        }
        tk::spline s(X,Y);
        for (size_t i = 0; i < numSymbols; i++)
        {
            for (size_t j = 0; j < fftSize; j++)
            {
                std::complex<float> sampleToBeEq = eqBuffer[i*fftSize + j];
                double phaseCorr = s(j);
                out->at(i*fftSize+j) = sampleToBeEq * std::polar(1.0f, static_cast<float>(phaseCorr));
            }            
        }                
    }
}

template class OFDMDemod<std::complex<float>>;