#pragma once

#include <doctest/doctest.h>

#include <cmath>
#include <complex>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <random>
#include <string>
#include <vector>

#include "SampleSource.h"

using cf = std::complex<float>;

/** In-memory SampleSource test double. */
template<typename T>
class VectorSource : public SampleSource<T>
{
public:
    explicit VectorSource(std::vector<T> d, double rate = 1.0e6) : data(std::move(d))
    {
        this->SetRate(rate);
        this->SetRealSignal(std::is_same<T, float>::value);
    }
    size_t Count() override { return data.size(); }
    std::unique_ptr<std::vector<T>> GetSamples(size_t start, size_t length) override
    {
        if (start > data.size() || length > data.size() - start)
            return nullptr;
        requests++;
        return std::make_unique<std::vector<T>>(data.begin() + start, data.begin() + start + length);
    }
    std::vector<T> data;
    int requests = 0;
};

inline std::vector<cf> RandomComplex(size_t n, unsigned seed = 1)
{
    std::mt19937 gen(seed);
    std::normal_distribution<float> d(0.0f, 1.0f);
    std::vector<cf> v(n);
    for (auto &x : v) x = cf(d(gen), d(gen));
    return v;
}

inline std::vector<float> RandomReal(size_t n, unsigned seed = 1)
{
    std::mt19937 gen(seed);
    std::normal_distribution<float> d(0.0f, 1.0f);
    std::vector<float> v(n);
    for (auto &x : v) x = d(gen);
    return v;
}

inline std::vector<cf> ComplexTone(size_t n, double cyclesPerSample, double phase = 0.0)
{
    std::vector<cf> v(n);
    for (size_t i = 0; i < n; i++)
        v[i] = std::polar(1.0f, static_cast<float>(2.0 * M_PI * cyclesPerSample * i + phase));
    return v;
}

inline float Abs(float x) { return std::fabs(x); }
inline float Abs(cf x) { return std::abs(x); }

/**
 * The property Waveviewer's on-the-fly processing relies on: requesting any
 * window [start, start+len) gives exactly the samples that a single large
 * request over the whole signal would give.
 */
template<typename T>
void CheckScrollInvariant(SampleSource<T> &src, float tol = 1e-5f)
{
    const size_t n = src.Count();
    REQUIRE(n > 0);
    auto full = src.GetSamples(0, n);
    REQUIRE(full != nullptr);
    REQUIRE(full->size() == n);

    std::mt19937 gen(1234);
    const size_t lens[] = {1, 7, 64, 333, std::min<size_t>(n, 2000)};
    for (size_t len : lens) {
        if (len > n) continue;
        std::uniform_int_distribution<size_t> pos(0, n - len);
        size_t starts[] = {0, n - len, pos(gen), pos(gen), pos(gen)};
        for (size_t start : starts) {
            auto part = src.GetSamples(start, len);
            REQUIRE(part != nullptr);
            REQUIRE(part->size() == len);
            float maxErr = 0.0f;
            for (size_t i = 0; i < len; i++)
                maxErr = std::max(maxErr, Abs((*part)[i] - (*full)[start + i]));
            INFO("start=" << start << " len=" << len);
            CHECK(maxErr <= tol);
        }
    }
    // One past the end is rejected rather than read out of bounds.
    CHECK(src.GetSamples(n, 1) == nullptr);
    CHECK(src.GetSamples(n - 1, 2) == nullptr);
}

/** Unique temp file path, removed when the object goes out of scope. */
struct TempFile
{
    explicit TempFile(const std::string &suffix)
    {
        static int counter = 0;
        path = std::filesystem::temp_directory_path() /
               ("waveviewer_test_" + std::to_string(counter++) + "_" + suffix);
    }
    ~TempFile() { std::error_code ec; std::filesystem::remove(path, ec); }
    void Write(const std::vector<uint8_t> &bytes) const
    {
        std::ofstream f(path, std::ios::binary | std::ios::trunc);
        f.write(reinterpret_cast<const char *>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    }
    std::string str() const { return path.string(); }
    std::filesystem::path path;
};
