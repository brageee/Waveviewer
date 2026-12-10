#pragma once

#include <algorithm>
#include <complex>
#include <cstdint>
#include <memory>
#include <vector>
#include "AbstractSampleSource.h"
#include "Subscriber.h"

template<typename T>
class SampleSource : public AbstractSampleSource, public Subscriber
{
protected:
    int saveSize = 10000;

public:
    virtual ~SampleSource() { };    
    virtual std::unique_ptr<std::vector<T>> GetSamples(size_t start, size_t length) = 0;
    //virtual void invalidateEvent() { };
    std::type_index SampleType() override;    
    int GetSaveSize() { return saveSize; }
    void SetSaveSize(int size) { saveSize = size; }
};

/**
 * Fetch samples [start, start+length) from src, where start may be negative
 * and the range may extend past the end of the source. Samples outside
 * [0, src.Count()) are returned as zeros. Never returns nullptr.
 *
 * This gives processing blocks a well-defined (zero-padded) view of the
 * signal around the edges, so results do not depend on where a request starts.
 */
template<typename T>
std::unique_ptr<std::vector<T>> GetSamplesPadded(SampleSource<T> &src, int64_t start, size_t length)
{
    auto dest = std::make_unique<std::vector<T>>(length, T(0));
    const int64_t count = static_cast<int64_t>(src.Count());
    const int64_t end = start + static_cast<int64_t>(length);
    const int64_t a = std::max<int64_t>(start, 0);
    const int64_t b = std::min<int64_t>(end, count);
    if (a < b) {
        auto samples = src.GetSamples(static_cast<size_t>(a), static_cast<size_t>(b - a));
        if (samples != nullptr) {
            std::copy(samples->begin(), samples->begin() + std::min<size_t>(samples->size(), b - a),
                      dest->begin() + (a - start));
        }
    }
    return dest;
}

/** Floor division for (possibly negative) sample offsets. */
inline int64_t FloorDiv(int64_t a, int64_t b)
{
    int64_t q = a / b;
    if ((a % b != 0) && ((a < 0) != (b < 0)))
        --q;
    return q;
}
