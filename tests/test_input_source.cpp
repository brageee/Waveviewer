#include "TestHelpers.h"

#include <cstring>
#include "InputSource.h"

namespace {
// Known test values, exactly representable in every format below.
const std::vector<int> kInts = {0, 1, -1, 100, -128, 127, 32767, -32768, 12345, -12345};

void PutLE16(std::vector<uint8_t> &b, int16_t v) { b.push_back(uint8_t(v & 0xff)); b.push_back(uint8_t((uint16_t(v) >> 8) & 0xff)); }
void PutBE16(std::vector<uint8_t> &b, int16_t v) { b.push_back(uint8_t((uint16_t(v) >> 8) & 0xff)); b.push_back(uint8_t(v & 0xff)); }
void PutF32(std::vector<uint8_t> &b, float f, bool bigEndian)
{
    uint32_t u;
    std::memcpy(&u, &f, 4);
    for (int i = 0; i < 4; i++) {
        int shift = bigEndian ? 24 - 8 * i : 8 * i;
        b.push_back(uint8_t((u >> shift) & 0xff));
    }
}
void PutF64LE(std::vector<uint8_t> &b, double d)
{
    uint64_t u;
    std::memcpy(&u, &d, 8);
    for (int i = 0; i < 8; i++) b.push_back(uint8_t((u >> (8 * i)) & 0xff));
}

int16_t I16(int v) { return static_cast<int16_t>(std::max(-32768, std::min(32767, v))); }
int8_t I8(int v) { return static_cast<int8_t>(std::max(-128, std::min(127, v))); }

template<typename T>
std::unique_ptr<InputSource<T>> Open(const TempFile &f, DataType dt)
{
    auto src = std::make_unique<InputSource<T>>();
    FileInfo info;
    info.filename = f.str();
    info.datatype = dt;
    REQUIRE(src->OpenFile(info) > 0);
    return src;
}

template<typename T>
void CheckAll(InputSource<T> &src, const std::vector<T> &expect)
{
    REQUIRE(src.Count() == expect.size());
    auto all = src.GetSamples(0, expect.size());
    REQUIRE(all != nullptr);
    for (size_t i = 0; i < expect.size(); i++) {
        INFO("sample " << i);
        CHECK(Abs((*all)[i] - expect[i]) < 1e-6f);
    }
    // Random access in the middle uses the right byte offset.
    auto mid = src.GetSamples(3, 2);
    REQUIRE(mid != nullptr);
    CHECK(Abs((*mid)[0] - expect[3]) < 1e-6f);
    CHECK(Abs((*mid)[1] - expect[4]) < 1e-6f);
    // Past the end is rejected, and does not break later reads.
    CHECK(src.GetSamples(expect.size() - 1, 2) == nullptr);
    auto last = src.GetSamples(expect.size() - 1, 1);
    REQUIRE(last != nullptr);
    CHECK(Abs((*last)[0] - expect.back()) < 1e-6f);
}
}

TEST_CASE("InputSource decodes every complex format")
{
    const size_t n = kInts.size();
    std::vector<cf> expectF(n), expect16(n), expect8(n), expectU8(n);
    std::vector<uint8_t> cf32le, cf32be, cd64, ci16le, ci16be, ci8, cu8;
    for (size_t i = 0; i < n; i++) {
        const float re = kInts[i] * 0.5f, im = -kInts[i] * 0.25f;
        expectF[i] = cf(re, im);
        PutF32(cf32le, re, false); PutF32(cf32le, im, false);
        PutF32(cf32be, re, true);  PutF32(cf32be, im, true);
        PutF64LE(cd64, re);        PutF64LE(cd64, im);

        const int16_t a = I16(kInts[i]), b = I16(-kInts[i] / 2);
        expect16[i] = cf(a * kS16F32, b * kS16F32);
        PutLE16(ci16le, a); PutLE16(ci16le, b);
        PutBE16(ci16be, a); PutBE16(ci16be, b);

        const int8_t c = I8(kInts[i]), d = I8(-kInts[i] / 3);
        expect8[i] = cf(c * kS8F32, d * kS8F32);
        ci8.push_back(uint8_t(c)); ci8.push_back(uint8_t(d));

        const uint8_t e = uint8_t(kInts[i] & 0xff), g = uint8_t(200 + i);
        expectU8[i] = cf((e - 127.4f) * kS8F32, (g - 127.4f) * kS8F32);
        cu8.push_back(e); cu8.push_back(g);
    }
    struct Case { const char *name; DataType dt; std::vector<uint8_t> *bytes; std::vector<cf> *expect; };
    Case cases[] = {
        {"CF32 little endian", COMPLEX_FLOAT32_BYTE_SWAPPED, &cf32le, &expectF},
        {"CF32 big endian",    COMPLEX_FLOAT32,              &cf32be, &expectF},
        {"CD64",               COMPLEX_DOUBLE,               &cd64,   &expectF},
        {"CI16 little endian", COMPLEX_INT16_LITTLE_ENDIAN,  &ci16le, &expect16},
        {"CI16 big endian",    COMPLEX_INT16_BIG_ENDIAN,     &ci16be, &expect16},
        {"CI8",                COMPLEX_INT8,                 &ci8,    &expect8},
        {"CU8",                COMPLEX_UINT8,                &cu8,    &expectU8},
    };
    for (auto &c : cases) {
        INFO(c.name);
        TempFile f("c.bin");
        f.Write(*c.bytes);
        auto src = Open<cf>(f, c.dt);
        CheckAll(*src, *c.expect);
    }
}

TEST_CASE("InputSource decodes every real format")
{
    const size_t n = kInts.size();
    std::vector<float> expectF(n), expect16(n), expect8(n), expectU8(n);
    std::vector<uint8_t> f32le, f32be, d64, i16le, i16be, i8, u8;
    for (size_t i = 0; i < n; i++) {
        const float v = kInts[i] * 0.5f;
        expectF[i] = v;
        PutF32(f32le, v, false);
        PutF32(f32be, v, true);
        PutF64LE(d64, v);
        const int16_t a = I16(kInts[i]);
        expect16[i] = a * kS16F32;
        PutLE16(i16le, a);
        PutBE16(i16be, a);
        const int8_t c = I8(kInts[i]);
        expect8[i] = c * kS8F32;
        i8.push_back(uint8_t(c));
        const uint8_t e = uint8_t(kInts[i] & 0xff);
        expectU8[i] = (e - 127.4f) * kS8F32;
        u8.push_back(e);
    }
    struct Case { const char *name; DataType dt; std::vector<uint8_t> *bytes; std::vector<float> *expect; };
    Case cases[] = {
        {"F32 little endian", REAL_FLOAT32_BYTE_SWAPPED, &f32le, &expectF},
        {"F32 big endian",    REAL_FLOAT32,              &f32be, &expectF},
        {"D64",               REAL_DOUBLE,               &d64,   &expectF},
        {"I16 little endian", REAL_INT16_LITTLE_ENDIAN,  &i16le, &expect16},
        {"I16 big endian",    REAL_INT16_BIG_ENDIAN,     &i16be, &expect16},
        {"I8",                REAL_INT8,                 &i8,    &expect8},
        {"U8",                REAL_UINT8,                &u8,    &expectU8},
    };
    for (auto &c : cases) {
        INFO(c.name);
        TempFile f("r.bin");
        f.Write(*c.bytes);
        auto src = Open<float>(f, c.dt);
        CheckAll(*src, *c.expect);
    }
}

TEST_CASE("InputSource error handling")
{
    InputSource<cf> src;
    FileInfo info;
    SUBCASE("missing file") {
        info.filename = "this/file/does/not/exist.bin";
        info.datatype = COMPLEX_FLOAT32_BYTE_SWAPPED;
        CHECK(src.OpenFile(info) == 0);
        CHECK(src.Count() == 0);
        CHECK(src.GetSamples(0, 1) == nullptr);
    }
    SUBCASE("real data type on a complex source") {
        TempFile f("x.bin");
        f.Write(std::vector<uint8_t>(64, 0));
        info.filename = f.str();
        info.datatype = REAL_FLOAT32;
        CHECK(src.OpenFile(info) == 0);
        CHECK(src.GetSamples(0, 1) == nullptr);
    }
    SUBCASE("reopening replaces the previous file") {
        TempFile a("a.bin"), b("b.bin");
        a.Write(std::vector<uint8_t>(8 * 10, 0));
        b.Write(std::vector<uint8_t>(8 * 3, 0));
        info.datatype = COMPLEX_FLOAT32_BYTE_SWAPPED;
        info.filename = a.str();
        REQUIRE(src.OpenFile(info) > 0);
        CHECK(src.Count() == 10);
        info.filename = b.str();
        REQUIRE(src.OpenFile(info) > 0);
        CHECK(src.Count() == 3);
    }
    SUBCASE("trailing partial sample is ignored") {
        TempFile f("p.bin");
        f.Write(std::vector<uint8_t>(8 * 4 + 5, 0));
        info.filename = f.str();
        info.datatype = COMPLEX_FLOAT32_BYTE_SWAPPED;
        REQUIRE(src.OpenFile(info) > 0);
        CHECK(src.Count() == 4);
    }
}

// Needs ~4 GiB of disk on Windows (NTFS does not make this file sparse), so it
// is skipped by default. Run with: waveviewer_tests --no-skip -tc="*4 GiB*"
TEST_CASE("InputSource supports files with more than 2^31 samples" * doctest::skip())
{
    // 2^31 + 10 complex int8 samples (~4 GiB): exercises 64-bit offsets.
    TempFile f("big.bin");
    const uint64_t numSamples = (uint64_t(1) << 31) + 10;
    {
        std::ofstream o(f.path, std::ios::binary | std::ios::trunc);
        o.seekp(static_cast<std::streamoff>(numSamples * 2 - 2));
        const char last[2] = {64, -64};
        o.write(last, 2);
    }
    InputSource<cf> src;
    FileInfo info;
    info.filename = f.str();
    info.datatype = COMPLEX_INT8;
    REQUIRE(src.OpenFile(info) > 0);
    CHECK(src.Count() == numSamples);
    auto y = src.GetSamples(numSamples - 1, 1);
    REQUIRE(y != nullptr);
    CHECK((*y)[0] == cf(64 * kS8F32, -64 * kS8F32));
}
