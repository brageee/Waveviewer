#include "FreqShift.h"

#include <cmath>

template <typename T>
FreqShift<T>::FreqShift(std::shared_ptr<SampleSource<T>> src, float shift) 
{
    
}

template <>
FreqShift<float>::FreqShift(std::shared_ptr<SampleSource<float>> src, float shift) : SampleProc(src), shift(shift)
{
    _rate = src->Rate();
    normShift = (_rate != 0.0) ? shift/_rate : 0.0;
}


template <>
FreqShift<std::complex<float>>::FreqShift(std::shared_ptr<SampleSource<std::complex<float>>> src, float shift) : SampleProc(src), shift(shift)
{
    _rate = src->Rate();
    normShift = (_rate != 0.0) ? shift/_rate : 0.0;
}

template <typename T>
void FreqShift<T>::SetShift(float s) 
{
    shift = s;
    normShift = (_rate != 0.0) ? shift/_rate : 0.0;
}

template <typename T>
void FreqShift<T>::Work(void* input, void* output, size_t count, int64_t sampleid)
{ 
}

namespace {
// Phase (radians, in [0, 2pi)) of an oscillator with normalized frequency
// `normShift` (cycles/sample) at absolute sample index `n`. Computed in double
// so it stays exact far into large files.
inline double AbsolutePhase(double normShift, int64_t n)
{
    double cycles = normShift * static_cast<double>(n);
    cycles -= std::floor(cycles);
    return 2.0 * M_PI * cycles;
}
}

template <>
void FreqShift<float>::Work(void* input, void* output, size_t count, int64_t sampleid)
{
    auto in = static_cast<std::vector<float>*>(input);
    auto out = static_cast<std::vector<float>*>(output);
    out->resize(count);
    const double thetaInc = 2.0 * M_PI * normShift;
    double theta = AbsolutePhase(normShift, sampleid);
    for (size_t i = 0; i < count; i++)
    {
        (*out)[i] = (*in)[i] * static_cast<float>(std::sin(theta));
        theta += thetaInc;
        if (theta >= 2.0 * M_PI) theta -= 2.0 * M_PI;
        else if (theta < 0.0)    theta += 2.0 * M_PI;
    }
}

template <>
void FreqShift<std::complex<float>>::Work(void* input, void* output, size_t count, int64_t sampleid)
{
    auto in = static_cast<std::vector<std::complex<float>>*>(input);
    auto out = static_cast<std::vector<std::complex<float>>*>(output);
    out->resize(count);
    const double thetaInc = 2.0 * M_PI * normShift;
    double theta = AbsolutePhase(normShift, sampleid);
    for (size_t i = 0; i < count; i++)
    {
        (*out)[i] = (*in)[i] * std::polar(1.0f, static_cast<float>(theta));
        theta += thetaInc;
        if (theta >= 2.0 * M_PI) theta -= 2.0 * M_PI;
        else if (theta < 0.0)    theta += 2.0 * M_PI;
    }
}

template class FreqShift<std::complex<float>>;
template class FreqShift<float>;