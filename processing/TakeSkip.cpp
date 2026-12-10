#include "TakeSkip.h"

template <typename T>
TakeSkip<T>::TakeSkip(std::shared_ptr<SampleSource<T>> src, TakeSkipVars vars) : SampleProc<T, T>(src)
{
    Reconfigure(vars);
}

template <typename T>
TakeSkip<T>::~TakeSkip()
{
}

template <typename T>
bool TakeSkip<T>::IsValidPattern(const std::vector<int> &pattern)
{
    int64_t consumed = 0, produced = 0;
    for (int p : pattern) {
        if (p == 0) consumed++;
        else if (p == 1) { consumed++; produced++; }
        else if (p == 2) produced++;
        else return false;
    }
    return consumed > 0 && produced > 0;
}

template <typename T>
void TakeSkip<T>::AnalyzePattern()
{
    outputMap.clear();
    samplesReqFromSrc = 0;
    valid = IsValidPattern(takeSkipPattern);
    if (!valid) {
        samplesProduced = 0;
        resampleRate = 0.0;
        return;
    }
    for (int p : takeSkipPattern) {
        if (p == 0)      { samplesReqFromSrc++; }
        else if (p == 1) { outputMap.push_back(samplesReqFromSrc); samplesReqFromSrc++; }
        else if (p == 2) { outputMap.push_back(-1); }
    }
    samplesProduced = static_cast<int64_t>(outputMap.size());
    resampleRate = static_cast<double>(samplesProduced) / static_cast<double>(samplesReqFromSrc);
}

template <typename T>
void TakeSkip<T>::Reconfigure(TakeSkipVars vars)
{
    takeSkipPattern = vars.pattern;
    sampleReference = vars.sampleReference;
    AnalyzePattern();
}

template <typename T>
size_t TakeSkip<T>::Count()
{
    const int64_t srcCount = static_cast<int64_t>(this->src->Count());
    if (!valid || srcCount == 0)
        return 0;
    const int64_t q0 = FloorDiv(-sampleReference, samplesReqFromSrc);
    const int64_t qLast = FloorDiv(srcCount - 1 - sampleReference, samplesReqFromSrc);
    return static_cast<size_t>((qLast - q0 + 1) * samplesProduced);
}

template <typename T>
std::unique_ptr<std::vector<T>> TakeSkip<T>::GetSamples(size_t start, size_t length)
{
    if (!valid || start + length > Count())
        return nullptr;
    auto dest = std::make_unique<std::vector<T>>(length, T(0));
    if (length == 0)
        return dest;

    const int64_t q0 = FloorDiv(-sampleReference, samplesReqFromSrc);
    const int64_t n0 = static_cast<int64_t>(start);
    const int64_t n1 = n0 + static_cast<int64_t>(length) - 1;
    const int64_t qa = q0 + n0 / samplesProduced;
    const int64_t qb = q0 + n1 / samplesProduced;

    const int64_t srcStart = sampleReference + qa * samplesReqFromSrc;
    auto samples = GetSamplesPadded(*this->src, srcStart, static_cast<size_t>((qb - qa + 1) * samplesReqFromSrc));

    for (int64_t n = n0; n <= n1; n++) {
        const int64_t q = q0 + n / samplesProduced;
        const int64_t j = n % samplesProduced;
        const int64_t off = outputMap[static_cast<size_t>(j)];
        if (off >= 0)
            (*dest)[static_cast<size_t>(n - n0)] = (*samples)[static_cast<size_t>((q - qa) * samplesReqFromSrc + off)];
    }
    return dest;
}

template <typename T>
void TakeSkip<T>::Work(void* input, void* output, size_t count, int64_t sampleid)
{
    // Not used: GetSamples() maps output indices directly.
}

template class TakeSkip<std::complex<float>>;
template class TakeSkip<float>;
