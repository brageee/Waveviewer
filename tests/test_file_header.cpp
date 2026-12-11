#include "TestHelpers.h"

#include <cstring>
#include "FileHeader.h"
#include "InputSource.h"

namespace {

using Bytes = std::vector<uint8_t>;
using cf = std::complex<float>;

void Put(Bytes &b, const std::string &s) { b.insert(b.end(), s.begin(), s.end()); }
void PutLE(Bytes &b, uint64_t v, int n) { for (int i = 0; i < n; i++) b.push_back(uint8_t((v >> (8 * i)) & 0xff)); }
void PutI16(Bytes &b, int16_t v) { PutLE(b, uint16_t(v), 2); }
void PutF32(Bytes &b, float f) { uint32_t u; std::memcpy(&u, &f, 4); PutLE(b, u, 4); }
void PutF64(Bytes &b, double d) { uint64_t u; std::memcpy(&u, &d, 8); PutLE(b, u, 8); }

const std::vector<std::pair<int16_t, int16_t>> kIQ = {{0, 1}, {-1, 32767}, {-32768, 12345}, {100, -100}};

Bytes IQPayload()
{
    Bytes d;
    for (auto &s : kIQ) { PutI16(d, s.first); PutI16(d, s.second); }
    return d;
}

uint32_t WvChecksum(const Bytes &d)
{
    uint32_t x = 0xA50F74FFu;
    for (size_t i = 0; i + 4 <= d.size(); i += 4)
        x ^= uint32_t(d[i]) | (uint32_t(d[i + 1]) << 8) | (uint32_t(d[i + 2]) << 16) | (uint32_t(d[i + 3]) << 24);
    return x;
}

/** A WV file as R&S instruments write it (padding tag, checksum), or as other tools do (no padding, "#" after a space, checksum 0). */
Bytes MakeWv(bool instrumentStyle, uint32_t checksumOverride = 0, bool withWaveform = true)
{
    const Bytes data = IQPayload();
    Bytes b;
    const uint32_t sum = checksumOverride ? checksumOverride : instrumentStyle ? WvChecksum(data) : 0;
    Put(b, instrumentStyle ? "{TYPE:SMU-WV,          " + std::to_string(sum) + "}" : "{TYPE: SMU-WV,0}");
    Put(b, "{COPYRIGHT:Rohde&Schwarz}{DATE:2026-11-20;19:20:57}{COMMENT:test}");
    Put(b, "{SAMPLES:" + std::to_string(kIQ.size()) + "}{CLOCK:4.000000000000000000e+06}{LEVEL OFFS:9.3,5.2}");
    if (instrumentStyle) {
        Put(b, "{EMPTYTAG-101:#");
        b.insert(b.end(), 100, ' ');
        Put(b, "}");
    }
    if (withWaveform) {
        Put(b, "{WAVEFORM-" + std::to_string(data.size() + 1) + (instrumentStyle ? ":#" : ": #"));
        b.insert(b.end(), data.begin(), data.end());
        Put(b, "}");
    }
    return b;
}

Bytes MakeNpy(const std::string &descr, const std::string &shape, const Bytes &data)
{
    std::string dict = "{'descr': '" + descr + "', 'fortran_order': False, 'shape': " + shape + ", }";
    while ((10 + dict.size() + 1) % 64) dict += ' ';
    dict += '\n';
    Bytes b;
    Put(b, std::string("\x93NUMPY\x01\x00", 8));
    PutLE(b, dict.size(), 2);
    Put(b, dict);
    b.insert(b.end(), data.begin(), data.end());
    return b;
}

struct ZipEntry { std::string name; Bytes data; uint16_t method; };

/** Minimal zip writer (no CRC: the reader does not check it). */
Bytes MakeZip(const std::vector<ZipEntry> &entries)
{
    Bytes b, cd;
    for (const auto &e : entries) {
        const uint64_t local = b.size();
        PutLE(b, 0x04034b50, 4); PutLE(b, 20, 2); PutLE(b, 0, 2); PutLE(b, e.method, 2);
        PutLE(b, 0, 4); PutLE(b, 0, 4); PutLE(b, e.data.size(), 4); PutLE(b, e.data.size(), 4);
        PutLE(b, e.name.size(), 2); PutLE(b, 0, 2); Put(b, e.name);
        b.insert(b.end(), e.data.begin(), e.data.end());

        PutLE(cd, 0x02014b50, 4); PutLE(cd, 20, 2); PutLE(cd, 20, 2); PutLE(cd, 0, 2); PutLE(cd, e.method, 2);
        PutLE(cd, 0, 4); PutLE(cd, 0, 4); PutLE(cd, e.data.size(), 4); PutLE(cd, e.data.size(), 4);
        PutLE(cd, e.name.size(), 2); PutLE(cd, 0, 2); PutLE(cd, 0, 2); PutLE(cd, 0, 2); PutLE(cd, 0, 2);
        PutLE(cd, 0, 4); PutLE(cd, local, 4); Put(cd, e.name);
    }
    const uint64_t cdOffset = b.size();
    b.insert(b.end(), cd.begin(), cd.end());
    PutLE(b, 0x06054b50, 4); PutLE(b, 0, 2); PutLE(b, 0, 2);
    PutLE(b, entries.size(), 2); PutLE(b, entries.size(), 2); PutLE(b, cd.size(), 4); PutLE(b, cdOffset, 4); PutLE(b, 0, 2);
    return b;
}

std::string Meta(const FileInfo &fm, const std::string &key)
{
    for (const auto &kv : fm.metadata)
        if (kv.first == key) return kv.second;
    return "";
}

template<typename T>
std::vector<T> ReadAll(const FileInfo &fm)
{
    InputSource<T> src;
    REQUIRE(src.OpenFile(fm) > 0);
    auto v = src.GetSamples(0, src.Count());
    REQUIRE(v != nullptr);
    return *v;
}

void CheckIQ(const std::vector<cf> &got)
{
    REQUIRE(got.size() == kIQ.size());
    for (size_t i = 0; i < kIQ.size(); i++) {
        CHECK(got[i].real() == doctest::Approx(kIQ[i].first * kS16F32));
        CHECK(got[i].imag() == doctest::Approx(kIQ[i].second * kS16F32));
    }
}

} // namespace

TEST_CASE("WV header: data at an odd offset is found and read exactly")
{
    TempFile f("plain.wv");
    f.Write(MakeWv(false));
    FileInfo fm;
    REQUIRE(ReadFileHeader(f.str(), fm));
    CHECK(fm.headerError.empty());
    CHECK(fm.datatype == COMPLEX_INT16_LITTLE_ENDIAN);
    CHECK(fm.sampleRate == doctest::Approx(4e6));
    CHECK(fm.dataLength == kIQ.size() * 4);
    CHECK(fm.dataOffset % 2 == 1); // as in third-party WV files: plain int16 reading misaligns
    CHECK(Meta(fm, "Checksum") == "not set");
    CheckIQ(ReadAll<cf>(fm)); // the closing '}' is not read as a sample
}

TEST_CASE("WV header: padding tag is skipped and the checksum verified")
{
    TempFile f("instr.wv");
    f.Write(MakeWv(true));
    FileInfo fm;
    REQUIRE(ReadFileHeader(f.str(), fm));
    CHECK(Meta(fm, "Checksum") == "OK");
    CHECK(Meta(fm, "Copyright") == "Rohde&Schwarz");
    CHECK(Meta(fm, "Level offset (dB)") == "RMS 9.3, peak 5.2");
    CheckIQ(ReadAll<cf>(fm));

    TempFile bad("bad.wv");
    bad.Write(MakeWv(true, 12345));
    FileInfo fb;
    REQUIRE(ReadFileHeader(bad.str(), fb));
    CHECK(Meta(fb, "Checksum").rfind("MISMATCH", 0) == 0);
}

TEST_CASE("WV header: no waveform tag is reported, not opened")
{
    TempFile f("nowave.wv");
    f.Write(MakeWv(false, 0, false));
    FileInfo fm;
    REQUIRE(ReadFileHeader(f.str(), fm));
    CHECK_FALSE(fm.headerError.empty());
    CHECK_FALSE(fm.supportedFormat);
}

TEST_CASE("NPY: complex64, (N,2) int16 and float64 arrays")
{
    SUBCASE("complex64 1-D") {
        Bytes d;
        for (auto &s : kIQ) { PutF32(d, s.first * kS16F32); PutF32(d, s.second * kS16F32); }
        TempFile f("c8.npy");
        f.Write(MakeNpy("<c8", "(4,)", d));
        FileInfo fm;
        REQUIRE(ReadFileHeader(f.str(), fm));
        CHECK(fm.datatype == COMPLEX_FLOAT32_BYTE_SWAPPED);
        CHECK(fm.dataOffset % 64 == 0); // NumPy pads the header to a multiple of 64
        CheckIQ(ReadAll<cf>(fm));
    }
    SUBCASE("int16 (N, 2) is interleaved I/Q") {
        TempFile f("i2.npy");
        f.Write(MakeNpy("<i2", "(4, 2)", IQPayload()));
        FileInfo fm;
        REQUIRE(ReadFileHeader(f.str(), fm));
        CHECK(fm.datatype == COMPLEX_INT16_LITTLE_ENDIAN);
        CHECK(fm.realOrComplex == 0);
        CheckIQ(ReadAll<cf>(fm));
    }
    SUBCASE("float64 real") {
        Bytes d;
        for (double v : {0.5, -0.25, 1.0}) PutF64(d, v);
        TempFile f("f8.npy");
        f.Write(MakeNpy("<f8", "(3,)", d));
        FileInfo fm;
        REQUIRE(ReadFileHeader(f.str(), fm));
        CHECK(fm.datatype == REAL_DOUBLE);
        CHECK(fm.sampleType == 3);
        auto v = ReadAll<float>(fm);
        REQUIRE(v.size() == 3);
        CHECK(v[1] == doctest::Approx(-0.25));
    }
    SUBCASE("unsupported dtype") {
        TempFile f("i4.npy");
        f.Write(MakeNpy("<i4", "(2,)", Bytes(8, 0)));
        FileInfo fm;
        REQUIRE(ReadFileHeader(f.str(), fm));
        CHECK_FALSE(fm.headerError.empty());
    }
}

TEST_CASE("NPZ: largest array is the signal, scalar fs is the sample rate")
{
    Bytes iq;
    for (auto &s : kIQ) { PutF64(iq, s.first * kS16F32); PutF64(iq, s.second * kS16F32); }
    Bytes fs;
    PutF64(fs, 2.5e6);
    Bytes small;
    PutF32(small, 1.0f); PutF32(small, 2.0f);

    TempFile f("arch.npz");
    f.Write(MakeZip({{"fs.npy", MakeNpy("<f8", "()", fs), 0},
                     {"window.npy", MakeNpy("<f4", "(2,)", small), 0},
                     {"iq.npy", MakeNpy("<c16", "(4,)", iq), 0}}));
    FileInfo fm;
    REQUIRE(ReadFileHeader(f.str(), fm));
    CHECK(fm.headerError.empty());
    CHECK(fm.datatype == COMPLEX_DOUBLE);
    CHECK(fm.sampleRate == doctest::Approx(2.5e6));
    CHECK(Meta(fm, "Signal").rfind("iq", 0) == 0);
    CheckIQ(ReadAll<cf>(fm));
}

TEST_CASE("NPZ: compressed members are reported")
{
    TempFile f("comp.npz");
    f.Write(MakeZip({{"iq.npy", Bytes(80, 0), 8}}));
    FileInfo fm;
    REQUIRE(ReadFileHeader(f.str(), fm));
    CHECK(fm.headerError.find("savez_compressed") != std::string::npos);
}

TEST_CASE("Raw sample files are left to filename detection")
{
    TempFile f("raw.cs16");
    f.Write(IQPayload());
    FileInfo fm;
    fm.sampleRate = 123.0;
    CHECK_FALSE(ReadFileHeader(f.str(), fm));
    CHECK(fm.sampleRate == 123.0);
    CHECK(fm.dataOffset == 0);
}
