#include "Resampler.h"

template <typename T>
Resampler<T>::Resampler(std::shared_ptr<SampleSource<T>> src, float _or, float ir, float _as)
    : SampleProc<T, T>(src), outputRate(_or), inputRate(ir), As(_as)
{
    if (inputRate <= 0.0) inputRate = 1.0;
    if (outputRate <= 0.0) outputRate = inputRate;
    resampler.Configure(outputRate / inputRate, As);
}

template <typename T>
Resampler<T>::~Resampler()
{
}

template <typename T>
void Resampler<T>::SetOutputRate(float r)
{
    outputRate = (r > 0.0f) ? r : inputRate;
    resampler.Configure(outputRate / inputRate, As);
}

template <typename T>
std::unique_ptr<std::vector<T>> Resampler<T>::GetSamples(size_t start, size_t length)
{
    if (start + length > Count())
        return nullptr;

    int64_t inStart;
    size_t inLen;
    resampler.InputRange(static_cast<int64_t>(start), length, inStart, inLen);
    auto input = GetSamplesPadded(*this->src, inStart, inLen);

    auto dest = std::make_unique<std::vector<T>>(length);
    resampler.Process(input->data(), inStart, input->size(), static_cast<int64_t>(start), length, dest->data());
    return dest;
}

template <typename T>
void Resampler<T>::Work(void* input, void* output, size_t count, int64_t sampleid)
{
    // Not used: GetSamples() resamples directly.
}

template class Resampler<std::complex<float>>;
template class Resampler<float>;
