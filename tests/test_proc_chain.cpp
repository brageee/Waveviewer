// Processing blocks must give the same output no matter where a request
// starts: the GUI only computes the visible window while you scroll.
#include "TestHelpers.h"

#include "AMDetect.h"
#include "DDC.h"
#include "FMDetect.h"
#include "FilterProc.h"
#include "FreqShift.h"
#include "ImagDetect.h"
#include "OFDMDemod.h"
#include "PhaseDetect.h"
#include "RealDetect.h"
#include "Resampler.h"
#include "TakeSkip.h"

namespace {
const size_t N = 20000;
const double FS = 1.0e6;

std::shared_ptr<VectorSource<cf>> ComplexNoise(size_t n = N) { return std::make_shared<VectorSource<cf>>(RandomComplex(n), FS); }
std::shared_ptr<VectorSource<float>> RealNoise(size_t n = N) { return std::make_shared<VectorSource<float>>(RandomReal(n), FS); }

FilterVars LowpassVars(double cutoff = 100e3)
{
    FilterVars v;
    v.filterType = 0;
    v.cutoff = cutoff;
    v.centerFreq = 0;
    v.attenuation = 60;
    return v;
}
}

TEST_CASE("FreqShift is scroll invariant and uses absolute phase")
{
    SUBCASE("complex") {
        FreqShift<cf> fs(ComplexNoise(), 123456.0f);
        CheckScrollInvariant(fs);
    }
    SUBCASE("real") {
        FreqShift<float> fs(RealNoise(), 123456.0f);
        CheckScrollInvariant(fs);
    }
    SUBCASE("shifting a tone at f0 by -f0 gives a constant") {
        const double f0 = 0.0123;
        auto src = std::make_shared<VectorSource<cf>>(ComplexTone(N, f0, 0.3), FS);
        FreqShift<cf> fs(src, static_cast<float>(-f0 * FS));
        auto y = fs.GetSamples(15000, 100);
        REQUIRE(y != nullptr);
        for (auto v : *y) {
            CHECK(std::abs(v) == doctest::Approx(1.0).epsilon(1e-4));
            CHECK(std::arg(v) == doctest::Approx(0.3).epsilon(1e-3));
        }
    }
    SUBCASE("sample 0 is processed (used to be left as 0)") {
        auto src = std::make_shared<VectorSource<cf>>(std::vector<cf>(100, cf(1, 0)), FS);
        FreqShift<cf> fs(src, 0.0f);
        auto y = fs.GetSamples(0, 10);
        REQUIRE(y != nullptr);
        CHECK((*y)[0] == cf(1, 0));
    }
}

TEST_CASE("Detectors are scroll invariant and process sample 0")
{
    auto c = ComplexNoise();
    auto r = RealNoise();
    RealDetect<cf> re(c);
    ImagDetect<cf> im(c);
    AMDetect<cf> am(c);
    PhaseDetect<cf> ph(c);
    FMDetect<cf> fm(c);
    RealDetect<float> rr(r);
    CheckScrollInvariant(re);
    CheckScrollInvariant(im);
    CheckScrollInvariant(am);
    CheckScrollInvariant(ph);
    CheckScrollInvariant(fm);
    CheckScrollInvariant(rr);
    CHECK((*re.GetSamples(0, 1))[0] == c->data[0].real());
    CHECK((*im.GetSamples(0, 1))[0] == c->data[0].imag());
    CHECK((*rr.GetSamples(0, 1))[0] == r->data[0]);
}

TEST_CASE("FilterProc is scroll invariant")
{
    SUBCASE("complex, designed from bandwidth") {
        FilterProc<cf> f(ComplexNoise(), LowpassVars());
        CheckScrollInvariant(f);
    }
    SUBCASE("complex, band-pass (center frequency)") {
        FilterVars v = LowpassVars(50e3);
        v.centerFreq = 200e3;
        FilterProc<cf> f(ComplexNoise(), v);
        CheckScrollInvariant(f);
    }
    SUBCASE("real") {
        FilterProc<float> f(RealNoise(), LowpassVars());
        CheckScrollInvariant(f);
    }
    SUBCASE("reconfigure between filter types does not crash and stays invariant") {
        FilterProc<cf> f(ComplexNoise(), LowpassVars());
        FilterVars v;
        v.filterType = 1;
        v.realTaps = {0.25f, 0.5f, 0.25f};
        f.Reconfigure(v);
        CheckScrollInvariant(f);
        v.filterType = 2;
        v.complexTaps = {cf(0.5f, 0.5f), cf(0.5f, -0.5f)};
        f.Reconfigure(v);
        CheckScrollInvariant(f);
        f.Reconfigure(LowpassVars());
        CheckScrollInvariant(f);
    }
}

TEST_CASE("FilterProc: impulse response equals the taps, from sample 0")
{
    std::vector<float> x(64, 0.0f);
    x[0] = 1.0f;
    auto src = std::make_shared<VectorSource<float>>(x, FS);
    FilterVars v;
    v.filterType = 1;
    v.realTaps = {1.0f, 2.0f, 3.0f, 4.0f};
    FilterProc<float> f(src, v);
    auto y = f.GetSamples(0, 8);
    REQUIRE(y != nullptr);
    // y[n] = sum_k h[k] x[n-k]: an impulse at n=0 reproduces the taps.
    std::vector<float> expect = {1, 2, 3, 4, 0, 0, 0, 0};
    for (size_t i = 0; i < expect.size(); i++)
        CHECK((*y)[i] == doctest::Approx(expect[i]));
}

TEST_CASE("SampleProc works on signals shorter than the filter history")
{
    // Used to request length+history samples from the source and get nullptr.
    auto src = std::make_shared<VectorSource<cf>>(RandomComplex(10), FS);
    FilterProc<cf> f(src, LowpassVars());
    auto y = f.GetSamples(0, 10);
    REQUIRE(y != nullptr);
    CHECK(y->size() == 10);
    CheckScrollInvariant(f);
}

TEST_CASE("Resampler")
{
    SUBCASE("is scroll invariant when decimating and interpolating") {
        for (double outRate : {370e3, 2.5e6, 1.0e6, 999e3}) {
            INFO("output rate " << outRate);
            Resampler<cf> rs(ComplexNoise(), static_cast<float>(outRate), static_cast<float>(FS), 60.0f);
            CHECK(rs.Count() == static_cast<size_t>(std::floor(N * outRate / FS)));
            CHECK(rs.Rate() == doctest::Approx(outRate));
            CheckScrollInvariant(rs);
        }
        Resampler<float> rr(RealNoise(), 444e3f, static_cast<float>(FS), 60.0f);
        CheckScrollInvariant(rr);
    }
    SUBCASE("preserves an in-band tone") {
        const double f = 0.02; // cycles per input sample
        for (double r : {0.37, 2.5}) {
            auto src = std::make_shared<VectorSource<cf>>(ComplexTone(N, f), FS);
            Resampler<cf> rs(src, static_cast<float>(r * FS), static_cast<float>(FS), 60.0f);
            const size_t start = rs.Count() / 2;
            auto y = rs.GetSamples(start, 50);
            REQUIRE(y != nullptr);
            for (size_t i = 0; i < y->size(); i++) {
                const double t = static_cast<double>(start + i) / r; // input time
                const cf expect = std::polar(1.0f, static_cast<float>(2.0 * M_PI * f * t));
                CHECK(std::abs((*y)[i] - expect) < 2e-3f);
            }
        }
    }
    SUBCASE("rejects a tone above the output Nyquist frequency") {
        auto src = std::make_shared<VectorSource<cf>>(ComplexTone(N, 0.3), FS);
        Resampler<cf> rs(src, static_cast<float>(0.25 * FS), static_cast<float>(FS), 60.0f);
        auto y = rs.GetSamples(rs.Count() / 2, 200);
        REQUIRE(y != nullptr);
        float peak = 0.0f;
        for (auto v : *y) peak = std::max(peak, std::abs(v));
        CHECK(peak < 0.01f); // > 40 dB down
    }
}

TEST_CASE("DDC is scroll invariant and reports its output rate")
{
    DDCProc<cf> ddc(ComplexNoise(), 150e3f, 250e3f, 100e3f, 60.0f);
    CHECK(ddc.Rate() == doctest::Approx(250e3));
    CHECK(ddc.Count() == N / 4);
    CheckScrollInvariant(ddc);

    DDCProc<cf> up(ComplexNoise(), -50e3f, 2.0e6f, 100e3f, 60.0f); // used to overflow its output buffer
    CheckScrollInvariant(up);

    DDCProc<float> real(RealNoise(), 150e3f, 400e3f, 100e3f, 60.0f);
    CheckScrollInvariant(real);
}

TEST_CASE("TakeSkip")
{
    std::vector<float> ramp(1000);
    for (size_t i = 0; i < ramp.size(); i++) ramp[i] = static_cast<float>(i);
    auto src = std::make_shared<VectorSource<float>>(ramp, FS);

    SUBCASE("t1s1 keeps even samples") {
        TakeSkipVars v;
        v.pattern = {1, 0};
        TakeSkip<float> ts(src, v);
        CHECK(ts.Count() == 500);
        CHECK(ts.Rate() == doctest::Approx(FS / 2));
        auto y = ts.GetSamples(0, 500);
        REQUIRE(y != nullptr);
        for (size_t i = 0; i < 500; i++) CHECK((*y)[i] == 2.0f * i);
        CheckScrollInvariant(ts);
    }
    SUBCASE("sample reference shifts the pattern (odd samples)") {
        TakeSkipVars v;
        v.pattern = {1, 0};
        v.sampleReference = 1;
        TakeSkip<float> ts(src, v);
        auto y = ts.GetSamples(1, 5);
        REQUIRE(y != nullptr);
        CHECK((*y)[0] == 1.0f);
        CHECK((*y)[4] == 9.0f);
        CheckScrollInvariant(ts);
    }
    SUBCASE("inserts produce zeros") {
        TakeSkipVars v;
        v.pattern = {1, 2, 2}; // t1d2
        TakeSkip<float> ts(src, v);
        CHECK(ts.Count() == 3000);
        auto y = ts.GetSamples(3, 6);
        REQUIRE(y != nullptr);
        std::vector<float> expect = {1, 0, 0, 2, 0, 0};
        for (size_t i = 0; i < expect.size(); i++) CHECK((*y)[i] == expect[i]);
        CheckScrollInvariant(ts);
    }
    SUBCASE("OFDM-like pattern s4(t7s1)7s4 is scroll invariant at a large reference") {
        TakeSkipVars v;
        v.pattern.insert(v.pattern.end(), 4, 0);
        for (int k = 0; k < 7; k++) { v.pattern.insert(v.pattern.end(), 7, 1); v.pattern.push_back(0); }
        v.pattern.insert(v.pattern.end(), 4, 0);
        v.sampleReference = 777;
        TakeSkip<cf> ts(ComplexNoise(), v);
        CheckScrollInvariant(ts);
    }
    SUBCASE("invalid patterns are rejected instead of dividing by zero / looping forever") {
        for (std::vector<int> p : {std::vector<int>{}, std::vector<int>{2, 2}, std::vector<int>{0, 0}}) {
            TakeSkipVars v;
            v.pattern = p;
            TakeSkip<float> ts(src, v);
            CHECK_FALSE(ts.Valid());
            CHECK(ts.Count() == 0);
            CHECK(ts.GetSamples(0, 1) == nullptr);
        }
    }
}

TEST_CASE("OFDMDemod")
{
    const int fft = 64, cp = 16, symbols = 60;
    // Build an OFDM signal from random QPSK symbols.
    std::mt19937 gen(5);
    std::uniform_int_distribution<int> bit(0, 1);
    std::vector<cf> signal;
    std::vector<cf> carriers(symbols * fft);
    for (int s = 0; s < symbols; s++) {
        std::vector<cf> td(fft);
        for (int k = 0; k < fft; k++) {
            carriers[s * fft + k] = cf(bit(gen) ? 1.0f : -1.0f, bit(gen) ? 1.0f : -1.0f);
        }
        for (int n = 0; n < fft; n++) {
            cf acc(0, 0);
            for (int k = 0; k < fft; k++)
                acc += carriers[s * fft + k] * std::polar(1.0f, static_cast<float>(2.0 * M_PI * k * n / fft));
            td[n] = acc / static_cast<float>(fft);
        }
        signal.insert(signal.end(), td.end() - cp, td.end()); // cyclic prefix
        signal.insert(signal.end(), td.begin(), td.end());
    }
    auto src = std::make_shared<VectorSource<cf>>(signal, FS);

    OFDMDemodVars v;
    v.fftSize = fft;
    v.cpLen = cp;
    v.sampleReference = 0;
    v.symStart = 0;
    v.initFreqShift = false;
    OFDMDemod<cf> demod(src, v);
    CHECK(demod.Count() == static_cast<size_t>(symbols * fft));
    CheckScrollInvariant(demod, 1e-4f);

    SUBCASE("a symbol reference after the start of the file still works") {
        v.sampleReference = 3 * (fft + cp);
        demod.Reconfigure(v);
        CHECK(demod.Count() == static_cast<size_t>(symbols * fft));
        CheckScrollInvariant(demod, 1e-4f);
    }
    SUBCASE("too few pilots no longer crash the spline equaliser") {
        v.pilotCarrierEq = true;
        v.pilotCarrierIndices = {5, 500, -3}; // only one valid index
        demod.Reconfigure(v);
        auto y = demod.GetSamples(0, 256);
        REQUIRE(y != nullptr);
    }
    SUBCASE("pilot equalisation is scroll invariant") {
        // Rotate the signal so the equaliser has a real correction to make.
        std::vector<cf> rotated(signal);
        for (size_t n = 0; n < rotated.size(); n++)
            rotated[n] *= std::polar(1.0f, 0.3f + 2e-5f * static_cast<float>(n));
        auto rsrc = std::make_shared<VectorSource<cf>>(rotated, FS);
        v.pilotCarrierEq = true;
        v.pilotCarrierIndices = {4, 12, 20, 28, 36, 44, 52, 60};
        for (int block : {1, 7, 32, 1000}) {
            for (int64_t ref : {int64_t(0), int64_t(5 * (fft + cp) + 3)}) {
                v.pilotEqBlockSymbols = block;
                v.sampleReference = ref;
                OFDMDemod<cf> eq(rsrc, v);
                INFO("block=" << block << " ref=" << ref);
                CheckScrollInvariant(eq, 1e-4f);
            }
        }
    }
}

TEST_CASE("Chained blocks stay scroll invariant")
{
    auto src = ComplexNoise(30000);
    auto shift = std::make_shared<FreqShift<cf>>(src, 100e3f);
    auto filt = std::make_shared<FilterProc<cf>>(shift, LowpassVars(80e3));
    auto rs = std::make_shared<Resampler<cf>>(filt, 300e3f, static_cast<float>(FS), 60.0f);
    CheckScrollInvariant(*rs);
}
