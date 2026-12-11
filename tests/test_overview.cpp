#include "TestHelpers.h"

#include "SignalOverview.h"

#include <cmath>

using processing::BuildOverview;

namespace {
// Counts how many samples the overview reads.
template <typename T>
struct CountingSource : VectorSource<T>
{
    using VectorSource<T>::VectorSource;
    std::unique_ptr<std::vector<T>> GetSamples(size_t start, size_t length) override
    {
        samplesRead += static_cast<int64_t>(length);
        return VectorSource<T>::GetSamples(start, length);
    }
    int64_t samplesRead = 0;
};

std::vector<float> SlowSine(size_t n, double periods)
{
    std::vector<float> v(n);
    for (size_t i = 0; i < n; i++)
        v[i] = static_cast<float>(std::sin(2.0 * M_PI * periods * static_cast<double>(i) / static_cast<double>(n)));
    return v;
}
}

TEST_CASE("Overview of a short signal is exact")
{
    std::vector<float> x(10000, 0.0f);
    x[1234] = 5.0f;  // one-sample spike
    x[8000] = -3.0f;
    CountingSource<float> src(x);
    auto ov = BuildOverview(src, 100, 1 << 20);
    REQUIRE(ov.min.size() == 100);
    CHECK(ov.exact);
    CHECK(ov.total == 10000);
    CHECK(src.samplesRead == 10000);
    CHECK(ov.max[12] == 5.0f);   // samples 1200..1299
    CHECK(ov.min[80] == -3.0f);  // samples 8000..8099
    CHECK(ov.max[11] == 0.0f);
    CHECK(ov.min[12] == 0.0f);
}

TEST_CASE("Overview of a long signal is strided within the read budget")
{
    const size_t n = 2000000;
    const int buckets = 500;
    const int64_t budget = 20000;
    CountingSource<float> src(SlowSine(n, 3.0));
    auto ov = BuildOverview(src, buckets, budget);
    REQUIRE(ov.min.size() == static_cast<size_t>(buckets));
    CHECK_FALSE(ov.exact);
    CHECK(src.samplesRead <= budget);
    CHECK(src.samplesRead >= budget / 2);

    // Each bucket spans 4000 samples. Its strided min/max must lie inside the
    // true range of that bucket and, for a slow sine, come close to it.
    for (int b = 0; b < buckets; b++) {
        const size_t b0 = static_cast<size_t>(b) * n / buckets, b1 = static_cast<size_t>(b + 1) * n / buckets;
        float tmin = 1e9f, tmax = -1e9f;
        for (size_t i = b0; i < b1; i++) { tmin = std::min(tmin, src.data[i]); tmax = std::max(tmax, src.data[i]); }
        INFO("bucket " << b);
        CHECK(ov.min[b] >= tmin);
        CHECK(ov.max[b] <= tmax);
        CHECK(ov.max[b] - ov.min[b] >= 0.6f * (tmax - tmin));
    }
}

TEST_CASE("Overview uses the real part of complex signals")
{
    std::vector<cf> x(1000, cf(0.0f, 0.0f));
    x[10] = cf(0.5f, 9.0f);
    x[990] = cf(-0.25f, -9.0f);
    VectorSource<cf> src(x);
    auto ov = BuildOverview(src, 10, 1 << 20);
    CHECK(ov.max[0] == 0.5f);
    CHECK(ov.min[9] == -0.25f);
}

TEST_CASE("Overview of a signal shorter than the bucket count, and of an empty one")
{
    VectorSource<float> src(std::vector<float>{1.0f, -2.0f, 3.0f});
    auto ov = BuildOverview(src, 2048);
    REQUIRE(ov.min.size() == 3);
    CHECK(ov.min[1] == -2.0f);
    CHECK(ov.max[2] == 3.0f);

    VectorSource<float> empty(std::vector<float>{});
    CHECK(BuildOverview(empty).Empty());
}
