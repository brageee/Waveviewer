#pragma once

#include <algorithm>
#include <complex>
#include <cstdint>
#include <limits>
#include <vector>

#include "SampleSource.h"

namespace processing
{
    /** Min/max envelope of a whole signal in a fixed number of buckets. */
    struct Overview
    {
        std::vector<float> min, max; // one entry per bucket
        int64_t total = 0;           // samples in the signal
        bool exact = false;          // every sample was read (no striding)
        bool Empty() const { return min.empty(); }
    };

    namespace overview_detail
    {
        inline float Value(float v) { return v; }
        inline float Value(const std::complex<float> &v) { return v.real(); }
    }

    /**
     * Build a min/max envelope of the real part of src in `buckets` buckets,
     * reading at most about `budget` samples, in requests of at most `block`
 * samples when the signal is read whole.
     *
     * A signal no longer than the budget is read whole, in large blocks, so the
     * envelope is exact. A longer one is strided: each bucket is split into
     * `probes` equal parts and one short run of samples is read from the middle
     * of each part. Every bucket is then sampled across its whole width with a
     * handful of seeks, and the cost no longer grows with the file. A brief
     * burst that falls between probes can be missed, so a strided envelope
     * shows the shape of the signal rather than guaranteed peaks.
     */
    template <typename T>
    Overview BuildOverview(SampleSource<T> &src, int buckets = 2048, int64_t budget = int64_t(1) << 21, int probes = 4,
                           int64_t block = int64_t(1) << 20)
    {
        Overview ov;
        ov.total = static_cast<int64_t>(src.Count());
        if (ov.total <= 0 || buckets <= 0)
            return ov;
        const int64_t numBuckets = std::min<int64_t>(buckets, ov.total);
        ov.min.assign(numBuckets, std::numeric_limits<float>::infinity());
        ov.max.assign(numBuckets, -std::numeric_limits<float>::infinity());

        // First sample of bucket b, computed without overflow for huge totals.
        auto bucketStart = [&](int64_t b) {
            return static_cast<int64_t>((static_cast<__int128>(b) * ov.total) / numBuckets);
        };
        auto bucketOf = [&](int64_t i) {
            return static_cast<int64_t>((static_cast<__int128>(i) * numBuckets) / ov.total);
        };
        auto add = [&](int64_t b, float v) {
            if (v != v) return; // ignore NaN
            ov.min[b] = std::min(ov.min[b], v);
            ov.max[b] = std::max(ov.max[b], v);
        };

        if (ov.total <= budget)
        {
            ov.exact = true;
            block = std::max<int64_t>(block, 1);
            for (int64_t s = 0; s < ov.total; s += block)
            {
                const int64_t n = std::min(block, ov.total - s);
                auto data = src.GetSamples(static_cast<size_t>(s), static_cast<size_t>(n));
                if (!data) { ov.exact = false; continue; }
                for (int64_t i = 0; i < static_cast<int64_t>(data->size()); i++)
                    add(bucketOf(s + i), overview_detail::Value((*data)[i]));
            }
        }
        else
        {
            probes = std::max(1, probes);
            const int64_t runLen = std::max<int64_t>(1, budget / (numBuckets * probes));
            for (int64_t b = 0; b < numBuckets; b++)
            {
                const int64_t b0 = bucketStart(b), b1 = bucketStart(b + 1);
                const int64_t width = b1 - b0;
                for (int p = 0; p < probes; p++)
                {
                    const int64_t p0 = b0 + width * p / probes, p1 = b0 + width * (p + 1) / probes;
                    const int64_t n = std::min(runLen, p1 - p0);
                    if (n <= 0) continue;
                    const int64_t s = p0 + (p1 - p0 - n) / 2; // centred in its part
                    auto data = src.GetSamples(static_cast<size_t>(s), static_cast<size_t>(n));
                    if (!data) continue;
                    for (const T &v : *data)
                        add(b, overview_detail::Value(v));
                }
            }
        }

        // A bucket that could not be read draws as a flat line at zero.
        for (int64_t b = 0; b < numBuckets; b++)
            if (ov.min[b] > ov.max[b])
                ov.min[b] = ov.max[b] = 0.0f;
        return ov;
    }
}
