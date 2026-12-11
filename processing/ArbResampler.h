#pragma once

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <vector>

namespace processing {

/**
 * Stateless arbitrary-rate resampler with random access.
 *
 * Output sample n is computed directly from the input around time
 * t = n / rate (in input samples) with a Kaiser-windowed sinc kernel:
 *
 *     y[n] = sum_k x[k] * g(n/rate - k)
 *
 * Because no state is carried between calls, any output range can be
 * computed independently and always gives the same values. This is what lets
 * Waveviewer recompute only the visible part of a processed signal while you
 * scroll, without the result depending on where the view started.
 *
 * The kernel low-pass cutoff is at the Nyquist frequency of the slower of the
 * input and output rates (anti-aliasing when decimating, anti-imaging when
 * interpolating). Its length follows from the requested stop-band attenuation.
 */
class ArbResampler
{
public:
    ArbResampler(double rate = 1.0, double attenuationDb = 60.0) { Configure(rate, attenuationDb); }

    void Configure(double newRate, double attenuationDb)
    {
        rate = (newRate > 0.0) ? newRate : 1.0;
        As = std::max(attenuationDb, 20.0);

        const double c = std::min(1.0, rate);       // relative bandwidth kept
        cutoff = 0.5 * c * kPassband;               // cycles / input sample
        const double transition = 0.5 * c * (1.0 - kPassband) * 2.0; // cycles / input sample
        // Kaiser estimate of the full filter length (input samples).
        const double N = (As - 7.95) / (14.36 * transition);
        halfWidth = std::max(1.0, std::ceil(0.5 * N));

        // Kaiser beta for the requested attenuation.
        if (As > 50.0)      beta = 0.1102 * (As - 8.7);
        else if (As > 21.0) beta = 0.5842 * std::pow(As - 21.0, 0.4) + 0.07886 * (As - 21.0);
        else                beta = 0.0;

        BuildTable();
    }

    double Rate() const { return rate; }
    double Attenuation() const { return As; }
    /** Kernel half width, in input samples. */
    int64_t HalfWidth() const { return static_cast<int64_t>(halfWidth); }

    /** Number of output samples for an input of inputCount samples. */
    size_t OutputCount(size_t inputCount) const
    {
        return static_cast<size_t>(std::floor(static_cast<double>(inputCount) * rate));
    }

    /** Input range [inStart, inStart+inLen) needed to compute outputs [outStart, outStart+outLen). */
    void InputRange(int64_t outStart, size_t outLen, int64_t &inStart, size_t &inLen) const
    {
        if (outLen == 0) { inStart = 0; inLen = 0; return; }
        const double t0 = static_cast<double>(outStart) / rate;
        const double t1 = static_cast<double>(outStart + static_cast<int64_t>(outLen) - 1) / rate;
        const int64_t k0 = static_cast<int64_t>(std::ceil(t0 - halfWidth));
        const int64_t k1 = static_cast<int64_t>(std::floor(t1 + halfWidth));
        inStart = k0;
        inLen = static_cast<size_t>(k1 - k0 + 1);
    }

    /**
     * Compute outputs [outStart, outStart+outLen) into out. `in` holds input
     * samples starting at absolute index inStart; samples outside the buffer
     * are treated as zero.
     */
    template<typename T>
    void Process(const T *in, int64_t inStart, size_t inLen, int64_t outStart, size_t outLen, T *out) const
    {
        const int64_t inEnd = inStart + static_cast<int64_t>(inLen); // exclusive
        const double scale = static_cast<double>(table.size() - 1) / halfWidth;
        for (size_t i = 0; i < outLen; i++)
        {
            const double t = static_cast<double>(outStart + static_cast<int64_t>(i)) / rate;
            int64_t k0 = static_cast<int64_t>(std::ceil(t - halfWidth));
            int64_t k1 = static_cast<int64_t>(std::floor(t + halfWidth));
            k0 = std::max(k0, inStart);
            k1 = std::min(k1, inEnd - 1);
            T acc = T(0);
            for (int64_t k = k0; k <= k1; k++)
            {
                const double pos = std::fabs(t - static_cast<double>(k)) * scale;
                const size_t idx = static_cast<size_t>(pos);
                if (idx + 1 >= table.size())
                    continue;
                const float frac = static_cast<float>(pos - static_cast<double>(idx));
                const float g = table[idx] + frac * (table[idx + 1] - table[idx]);
                acc += in[k - inStart] * g;
            }
            out[i] = acc;
        }
    }

private:
    static constexpr double kPassband = 0.9; // fraction of the slower Nyquist band kept flat
    static constexpr double kPointsPerLobe = 512.0;

    static double BesselI0(double x)
    {
        double sum = 1.0, term = 1.0;
        const double q = x * x / 4.0;
        for (int k = 1; k < 64; k++) {
            term *= q / (static_cast<double>(k) * k);
            sum += term;
            if (term < 1e-12 * sum) break;
        }
        return sum;
    }

    /** One-sided kernel table g(|tau|), tau in [0, halfWidth]. */
    void BuildTable()
    {
        const double lobes = 2.0 * cutoff * halfWidth;  // zero crossings within [0, halfWidth]
        const size_t n = static_cast<size_t>(std::ceil(std::max(lobes, 1.0) * kPointsPerLobe)) + 2;
        table.resize(n);
        const double i0beta = BesselI0(beta);
        for (size_t i = 0; i < n; i++)
        {
            const double tau = halfWidth * static_cast<double>(i) / static_cast<double>(n - 1);
            const double x = 2.0 * cutoff * tau;
            const double sinc = (x == 0.0) ? 1.0 : std::sin(M_PI * x) / (M_PI * x);
            const double u = tau / halfWidth;
            const double w = BesselI0(beta * std::sqrt(std::max(0.0, 1.0 - u * u))) / i0beta;
            table[i] = static_cast<float>(2.0 * cutoff * sinc * w);
        }
        table.back() = 0.0f;
    }

    double rate = 1.0;
    double As = 60.0;
    double cutoff = 0.5;
    double halfWidth = 1.0;
    double beta = 0.0;
    std::vector<float> table;
};

} // namespace processing
