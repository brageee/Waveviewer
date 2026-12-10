#include "TestHelpers.h"

#include "ArbResampler.h"
#include "Filter.h"
#include "Transformations.h"
#include "Utils.h"
#include "Windowing.h"

#include <iterator>
#include <set>

using namespace processing;

TEST_CASE("ArbResampler: constant input gives unit gain away from the edges")
{
    for (double rate : {0.01, 0.25, 1.0, 3.7}) {
        INFO("rate " << rate);
        ArbResampler r(rate, 60.0);
        std::vector<float> x(4000, 1.0f);
        const size_t nOut = r.OutputCount(x.size());
        std::vector<float> y(nOut);
        r.Process(x.data(), 0, x.size(), 0, nOut, y.data());
        const int64_t margin = static_cast<int64_t>(std::ceil(r.HalfWidth() * rate)) + 1;
        for (int64_t i = margin; i < static_cast<int64_t>(nOut) - margin; i++)
            REQUIRE(y[static_cast<size_t>(i)] == doctest::Approx(1.0).epsilon(2e-3));
    }
}

TEST_CASE("ArbResampler: InputRange covers every tap")
{
    ArbResampler r(0.5, 60.0);
    int64_t inStart;
    size_t inLen;
    r.InputRange(100, 10, inStart, inLen);
    // output 100 is at input time 200; the kernel spans +-HalfWidth input samples
    CHECK(inStart <= 200 - r.HalfWidth());
    CHECK(inStart + static_cast<int64_t>(inLen) - 1 >= 218 + r.HalfWidth());
}

TEST_CASE("Median and MovingAverage")
{
    filter::Median<float> m(3);
    m.push(5.0f); m.push(1.0f); m.push(3.0f);
    CHECK(m.median() == 3.0f);
    m.push(10.0f); // window is now {10, 1, 3}
    CHECK(m.median() == 3.0f);

    filter::Median<int> mi(5); // used to be sorted as if it held floats
    for (int v : {7, -2, 100, 4, 3}) mi.push(v);
    CHECK(mi.median() == 4);

    filter::MovingAverage<float> a(4);
    for (float v : {1.0f, 2.0f, 3.0f, 4.0f}) a.push(v);
    CHECK(a.mean() == doctest::Approx(2.5));
    a.push(10.0f);
    CHECK(a.mean() == doctest::Approx(4.75));
}

TEST_CASE("Interpolate does not modify its input")
{
    const std::vector<cf> in = RandomComplex(100);
    std::vector<cf> copy = in, out;
    filter::Interpolate(copy, out, 4);
    CHECK(copy == in);
    CHECK(out.size() >= 4 * in.size());
}

TEST_CASE("Windows are symmetric with unit energy, and short windows do not divide by zero")
{
    using namespace windowing;
    for (WindowType wt : {WINDOW_HAMMING, WINDOW_HANN, WINDOW_BLACKMANHARRIS, WINDOW_BLACKMANHARRIS7, WINDOW_FLATTOP}) {
        INFO("window " << static_cast<int>(wt));
        std::vector<float> w;
        SetupWindow(wt, 64, w);
        REQUIRE(w.size() == 64);
        double energy = 0;
        for (size_t i = 0; i < w.size(); i++) {
            CHECK(w[i] == doctest::Approx(w[w.size() - 1 - i]).epsilon(1e-4));
            energy += double(w[i]) * w[i];
        }
        CHECK(energy == doctest::Approx(1.0).epsilon(1e-4));

        SetupWindow(wt, 1, w);
        REQUIRE(w.size() == 1);
        CHECK(std::isfinite(w[0]));
        SetupWindow(wt, 0, w);
        CHECK(w.empty());
    }
}

TEST_CASE("FFT helpers")
{
    using namespace transforms;
    SUBCASE("fft followed by ifft returns the input") {
        auto x = RandomComplex(256);
        std::vector<cf> X, y;
        fftCFCF(x, X, 256);
        ifftCFCF(X, y, 256);
        REQUIRE(y.size() == 256);
        for (size_t i = 0; i < x.size(); i++)
            CHECK(std::abs(y[i] - x[i]) < 1e-4f);
    }
    SUBCASE("input shorter than the FFT is zero padded") {
        std::vector<cf> x(10, cf(1, 0)), X, y;
        fftCFCF(x, X, 64);
        REQUIRE(X.size() == 64);
        CHECK(X[0] == cf(10, 0));
        ifftCFCF(x, y, 64); // used to write fftSize results into a 10-element vector
        CHECK(y.size() == 64);
    }
    SUBCASE("a tone peaks in the right (fft-shifted) bin") {
        const unsigned fft = 256;
        const int bin = 20;
        auto x = ComplexTone(fft * 4, double(bin) / fft);
        std::vector<float> psd;
        PowerSpectrumWindowLog(x, psd, fft, fft, 1, 1, windowing::WINDOW_HANN);
        REQUIRE(psd.size() == fft);
        auto peak = std::max_element(psd.begin(), psd.end()) - psd.begin();
        CHECK(peak == fft / 2 + bin);
    }
    SUBCASE("window longer than the FFT does not overflow") {
        auto x = RandomComplex(4096);
        std::vector<float> psd;
        PowerSpectrumWindowLog(x, psd, 1024, 256, 1, 1, windowing::WINDOW_HANN);
        CHECK(psd.size() == 256);
    }
    SUBCASE("autoCorrTD wraps any delay") {
        std::vector<float> x = {1, 2, 3, 4}, y;
        autoCorrTD(x, y, -1);
        CHECK(y == std::vector<float>{4, 2, 6, 12});
        autoCorrTD(x, y, 9); // 9 mod 4 = 1
        CHECK(y == std::vector<float>{2, 6, 12, 4});
    }
}

TEST_CASE("LTTB downsampling stays within the destination")
{
    using utils::ExamplePoint;
    std::vector<ExamplePoint> src(100);
    for (size_t i = 0; i < src.size(); i++) src[i] = {float(i), float(i % 7)};

    SUBCASE("destination larger than source copies the source once") {
        std::vector<ExamplePoint> dst;
        utils::PointLttb::Downsample(src.begin(), src.size(), std::back_inserter(dst), 500);
        CHECK(dst.size() == src.size()); // used to write 500 points
    }
    SUBCASE("tiny destinations") {
        std::vector<ExamplePoint> dst;
        utils::PointLttb::Downsample(src.begin(), src.size(), std::back_inserter(dst), 2);
        CHECK(dst.size() == 2);
    }
    SUBCASE("normal case keeps first and last point") {
        std::vector<ExamplePoint> dst;
        utils::PointLttb::Downsample(src.begin(), src.size(), std::back_inserter(dst), 10);
        REQUIRE(dst.size() == 10);
        CHECK(dst.front().x == 0.0f);
        CHECK(dst.back().x == 99.0f);
    }
}

TEST_CASE("Sample source ids are unique")
{
    std::set<unsigned int> ids;
    for (int i = 0; i < 1000; i++) ids.insert(utils::GetRandomUInt());
    CHECK(ids.size() == 1000);
}
