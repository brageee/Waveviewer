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

// ---------------------------------------------------------------------------
// Power spectrum scaling: 0 dBFS = full-scale sinusoid
// ---------------------------------------------------------------------------
namespace
{
    float PeakDb(const std::vector<float> &psd) { return *std::max_element(psd.begin(), psd.end()); }

    std::vector<float> RealSine(size_t n, double cyclesPerSample, float amplitude)
    {
        std::vector<float> v(n);
        for (size_t i = 0; i < n; i++)
            v[i] = amplitude * static_cast<float>(std::cos(2.0 * M_PI * cyclesPerSample * i));
        return v;
    }
}

TEST_CASE("PowerSpectrumWindowLog reads tones in dBFS for every window")
{
    using namespace transforms;
    const unsigned fft = 512;
    const double f = 37.0 / fft; // on a bin centre
    for (auto w : {windowing::WINDOW_HAMMING, windowing::WINDOW_HANN, windowing::WINDOW_BLACKMANHARRIS,
                   windowing::WINDOW_BLACKMANHARRIS7, windowing::WINDOW_FLATTOP}) {
        CAPTURE(int(w));
        std::vector<float> psd;
        auto c = ComplexTone(fft * 8, f);
        PowerSpectrumWindowLog(c, psd, fft, fft, 1, 1, w);
        CHECK(PeakDb(psd) == doctest::Approx(0.0).scale(1).epsilon(0.02));
        CHECK(std::max_element(psd.begin(), psd.end()) - psd.begin() == fft / 2 + 37);

        auto half = ComplexTone(fft * 8, f);
        for (auto &v : half) v *= 0.5f;
        PowerSpectrumWindowLog(half, psd, fft, fft, 1, 1, w);
        CHECK(PeakDb(psd) == doctest::Approx(-6.0206).epsilon(0.005));

        auto r = RealSine(fft * 8, f, 1.0f);
        PowerSpectrumWindowLog(r, psd, fft, fft, 1, 1, w);
        // one-sided: read the upper half (positive frequencies)
        std::vector<float> upper(psd.begin() + fft / 2, psd.end());
        CHECK(PeakDb(upper) == doctest::Approx(0.0).scale(1).epsilon(0.02));
    }
}

TEST_CASE("PowerSpectrumWindowLog: DC, zero padding, short input, upsampling")
{
    using namespace transforms;
    std::vector<float> psd;
    std::vector<float> dc(4096, 1.0f);
    PowerSpectrumWindowLog(dc, psd, 256, 256, 1, 1, windowing::WINDOW_HANN);
    CHECK(psd[128] == doctest::Approx(0.0).scale(1).epsilon(0.01)); // DC of 1 = full scale, not +6 dB

    // Window shorter than the FFT (zero padded): level unchanged
    auto c = ComplexTone(8192, 16.0 / 256);
    PowerSpectrumWindowLog(c, psd, 256, 1024, 1, 1, windowing::WINDOW_HANN);
    REQUIRE(psd.size() == 1024);
    CHECK(PeakDb(psd) == doctest::Approx(0.0).scale(1).epsilon(0.02));

    // Fewer samples than the window: a shorter window is used, level unchanged
    auto shortTone = ComplexTone(100, 0.25);
    PowerSpectrumWindowLog(shortTone, psd, 256, 256, 1, 1, windowing::WINDOW_HANN);
    CHECK(PeakDb(psd) > -1.5f); // tone between bins of the shorter window: within scalloping loss

    // Empty input does not crash and reports the floor
    std::vector<std::complex<float>> none;
    PowerSpectrumWindowLog(none, psd, 256, 256, 1, 1, windowing::WINDOW_HANN);
    REQUIRE(psd.size() == 256);
    CHECK(PeakDb(psd) < -200.0f);

    // Upsampled spectrum keeps the tone level
    for (int up : {2, 4}) {
        CAPTURE(up);
        PowerSpectrumWindowLog(c, psd, 256, 256, up, 1, windowing::WINDOW_HANN);
        REQUIRE(psd.size() == 256u * up);
        CHECK(PeakDb(psd) == doctest::Approx(0.0).scale(1).epsilon(0.1));
        PowerSpectrumWindowLog(c, psd, 256, 256, up, 2, windowing::WINDOW_HANN);
        CHECK(PeakDb(psd) == doctest::Approx(0.0).scale(1).epsilon(0.1));
    }

    // Squaring a full-scale tone gives a full-scale tone at twice the frequency
    PowerSpectrumWindowLog(c, psd, 256, 256, 1, 2, windowing::WINDOW_HANN);
    CHECK(std::max_element(psd.begin(), psd.end()) - psd.begin() == 128 + 32);
    CHECK(PeakDb(psd) == doctest::Approx(0.0).scale(1).epsilon(0.02));
}

TEST_CASE("PowerSpectrumWindowLog averages noise like Welch: floor = power * ENBW / L")
{
    using namespace transforms;
    const unsigned L = 256;
    auto x = RandomComplex(L * 400, 7); // variance 2 (1 per component)
    std::vector<float> psd;
    PowerSpectrumWindowLog(x, psd, L, L, 1, 1, windowing::WINDOW_HANN);
    double mean = 0;
    for (float v : psd) mean += std::pow(10.0, v / 10.0);
    mean /= psd.size();
    std::vector<float> taps(L);
    windowing::SetupWindow(windowing::WINDOW_HANN, L, taps);
    const double expected = 2.0 * EquivalentNoiseBandwidth(taps) / L;
    CHECK(mean == doctest::Approx(expected).epsilon(0.03));
    CHECK(EquivalentNoiseBandwidth(taps) == doctest::Approx(1.5).epsilon(0.01)); // Hann
}

TEST_CASE("SpectrogramFFT uses the same dBFS scale")
{
    using namespace transforms;
    const unsigned n = 256;
    fftwf_complex *in = (fftwf_complex *)fftwf_malloc(n * sizeof(fftwf_complex));
    fftwf_complex *out = (fftwf_complex *)fftwf_malloc(n * sizeof(fftwf_complex));
    fftwf_plan plan = fftwf_plan_dft_1d(n, in, out, FFTW_FORWARD, FFTW_ESTIMATE);
    std::vector<float> taps(n), col;
    windowing::SetupWindow(windowing::WINDOW_HAMMING, n, taps);

    auto c = ComplexTone(n, 10.0 / n);
    SpectrogramFFT(c, col, n, n, windowing::WINDOW_HAMMING, plan, in, out, taps);
    CHECK(PeakDb(col) == doctest::Approx(0.0).scale(1).epsilon(0.02));

    auto r = RealSine(n, 10.0 / n, 1.0f);
    std::vector<std::complex<float>> rc(r.begin(), r.end());
    SpectrogramFFT(rc, col, n, n, windowing::WINDOW_HAMMING, plan, in, out, taps, true);
    CHECK(col[n / 2 + 10] == doctest::Approx(0.0).scale(1).epsilon(0.05));
    SpectrogramFFT(r, col, n, n, windowing::WINDOW_HAMMING, plan, in, out, taps);
    CHECK(col[n / 2 + 10] == doctest::Approx(0.0).scale(1).epsilon(0.05));

    fftwf_destroy_plan(plan);
    fftwf_free(in);
    fftwf_free(out);
}
