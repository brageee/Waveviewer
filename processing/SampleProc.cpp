#include "SampleProc.h"

template <typename Tin, typename Tout>
SampleProc<Tin, Tout>::SampleProc(std::shared_ptr<SampleSource<Tin>> src) : src(src)
{
	
}

template <typename Tin, typename Tout>
std::unique_ptr<std::vector<Tout>> SampleProc<Tin, Tout>::GetSamples(size_t start, size_t length)
{
    if (start + length > Count())
        return nullptr;

    // Work() receives `history` extra samples before `start` (zeros before the
    // beginning of the source) so that e.g. filters are fully primed. The
    // output is therefore identical no matter where the request starts.
    const int64_t first = static_cast<int64_t>(start) - static_cast<int64_t>(history);
    const size_t total = length + history;
    auto samples = GetSamplesPadded(*src, first, total);

    std::vector<Tout> temp(total);
    Work(samples.get(), &temp, total, first);
    temp.resize(total); // Work() implementations may resize; keep indices valid

    return std::make_unique<std::vector<Tout>>(temp.begin() + history, temp.end());
}

template class SampleProc<std::complex<float>, std::complex<float>>;
template class SampleProc<std::complex<float>, float>;
template class SampleProc<float, float>;
