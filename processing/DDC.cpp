#include "DDC.h"

#include <cmath>

template <typename T>
DDCProc<T>::DDCProc(std::shared_ptr<SampleSource<T>> src, float c, float _r, float _cutoff, float _as)
    : SampleProc<T, T>(src), outputRate(_r), As(_as), cutoff(_cutoff), center(c)
{
    inputRate = this->src->Rate();
    if (inputRate <= 0.0) inputRate = 1.0;
    Init();
}

template <typename T>
DDCProc<T>::~DDCProc()
{
    DestroyFilter();
}

template <typename T>
void DDCProc<T>::DestroyFilter()
{
    if (realFilter)    { firfilt_rrrf_destroy(realFilter);    realFilter = nullptr; }
    if (complexFilter) { firfilt_crcf_destroy(complexFilter); complexFilter = nullptr; }
}

template <typename T>
void DDCProc<T>::Init()
{
    if (outputRate <= 0.0) outputRate = inputRate;
    normShift = center / inputRate;
    resampler.Configure(outputRate / inputRate, As);

    filterLen = estimate_req_filter_len(0.05f, As);
    if (filterLen < 1) filterLen = 1;
    float fc = static_cast<float>(cutoff / inputRate);
    fc = std::min(std::max(fc, 1e-4f), 0.5f);
    std::vector<float> h(filterLen);
    liquid_firdes_kaiser(filterLen, fc, As, 0.0f, h.data());
    DestroyFilter();
    realFilter = firfilt_rrrf_create(h.data(), filterLen);
    complexFilter = firfilt_crcf_create(h.data(), filterLen);
}

template <typename T>
void DDCProc<T>::Reconfigure(float c, float _r, float _cutoff, float as)
{
    center = c;
    outputRate = _r;
    cutoff = _cutoff;
    As = as;
    Init();
}

namespace {
inline double DDCPhase(double normShift, int64_t n)
{
    double cycles = normShift * static_cast<double>(n);
    cycles -= std::floor(cycles);
    return 2.0 * M_PI * cycles;
}

// Mix down. Real signals keep the original behaviour (multiply by a sine).
inline void Mix(std::vector<float> &x, double normShift, int64_t first)
{
    const double inc = 2.0 * M_PI * normShift;
    double theta = DDCPhase(normShift, first);
    for (auto &v : x) {
        v *= static_cast<float>(std::sin(theta));
        theta += inc;
        if (theta >= 2.0 * M_PI) theta -= 2.0 * M_PI; else if (theta < 0.0) theta += 2.0 * M_PI;
    }
}
inline void Mix(std::vector<std::complex<float>> &x, double normShift, int64_t first)
{
    const double inc = 2.0 * M_PI * normShift;
    double theta = DDCPhase(normShift, first);
    for (auto &v : x) {
        v *= std::polar(1.0f, static_cast<float>(theta));
        theta += inc;
        if (theta >= 2.0 * M_PI) theta -= 2.0 * M_PI; else if (theta < 0.0) theta += 2.0 * M_PI;
    }
}
inline void Filter(firfilt_rrrf f, firfilt_crcf, std::vector<float> &x, std::vector<float> &y)
{
    firfilt_rrrf_reset(f);
    firfilt_rrrf_execute_block(f, x.data(), static_cast<unsigned int>(x.size()), y.data());
}
inline void Filter(firfilt_rrrf, firfilt_crcf f, std::vector<std::complex<float>> &x, std::vector<std::complex<float>> &y)
{
    firfilt_crcf_reset(f);
    firfilt_crcf_execute_block(f, x.data(), static_cast<unsigned int>(x.size()), y.data());
}
} // namespace

template <typename T>
std::unique_ptr<std::vector<T>> DDCProc<T>::GetSamples(size_t start, size_t length)
{
    if (start + length > Count())
        return nullptr;

    // Filtered-signal range needed by the resampler...
    int64_t inStart;
    size_t inLen;
    resampler.InputRange(static_cast<int64_t>(start), length, inStart, inLen);

    // ...plus filterLen-1 raw samples of history to prime the FIR.
    const int64_t history = static_cast<int64_t>(filterLen) - 1;
    const int64_t rawStart = inStart - history;
    auto raw = GetSamplesPadded(*this->src, rawStart, inLen + history);
    Mix(*raw, normShift, rawStart); // same sign convention as FreqShift: shift by +center

    std::vector<T> filtered(raw->size());
    Filter(realFilter, complexFilter, *raw, filtered);

    auto dest = std::make_unique<std::vector<T>>(length);
    resampler.Process(filtered.data() + history, inStart, inLen, static_cast<int64_t>(start), length, dest->data());
    return dest;
}

template <typename T>
void DDCProc<T>::Work(void* input, void* output, size_t count, int64_t sampleid)
{
    // Not used: GetSamples() does the full chain.
}

template class DDCProc<std::complex<float>>;
template class DDCProc<float>;
