#include "FileHeader.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <fstream>
#include <regex>
#include <sstream>
#include <vector>

namespace {

using Bytes = std::vector<uint8_t>;

uint16_t LE16(const uint8_t *p) { return uint16_t(p[0] | (p[1] << 8)); }
uint32_t LE32(const uint8_t *p) { return uint32_t(p[0]) | (uint32_t(p[1]) << 8) | (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24); }
uint64_t LE64(const uint8_t *p) { return uint64_t(LE32(p)) | (uint64_t(LE32(p + 4)) << 32); }

/** Read up to n bytes at offset; returns what could be read. */
Bytes ReadAt(std::ifstream &f, uint64_t offset, size_t n)
{
    Bytes b(n);
    f.clear();
    f.seekg(static_cast<std::streamoff>(offset), std::ios::beg);
    f.read(reinterpret_cast<char *>(b.data()), static_cast<std::streamsize>(n));
    b.resize(static_cast<size_t>(std::max<std::streamsize>(0, f.gcount())));
    f.clear();
    return b;
}

std::string Trim(const std::string &s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

bool ParseDouble(const std::string &s, double &out)
{
    std::istringstream is(Trim(s));
    is.imbue(std::locale::classic());
    double v;
    if (!(is >> v)) return false;
    out = v;
    return true;
}

void SetType(FileInfo &fm, DataType dt)
{
    fm.datatype = dt;
    DataTypeToFileConfigure(dt, fm.realOrComplex, fm.sampleType, fm.endianness);
    fm.supportedFormat = IsSupported(dt);
}

// ---------------------------------------------------------------------------
// Rohde & Schwarz waveform (.wv)
//
//   {TYPE: SMU-WV,<checksum>}{DATE:...}{CLOCK:<Hz>}{SAMPLES:<n>}...
//   {EMPTYTAG-<len>:#<padding>}{WAVEFORM-<len>:#<I0 Q0 I1 Q1 ... int16 LE>}
//
// The length in "-<len>" counts the '#' and everything after it up to the
// closing brace. The checksum is the XOR of all 32-bit I/Q words, starting
// from 0xA50F74FF; 0 means "not set".
// ---------------------------------------------------------------------------
bool ReadWv(std::ifstream &f, uint64_t fileSize, FileInfo &fm)
{
    Bytes head = ReadAt(f, 0, 6);
    if (head.size() < 6 || std::memcmp(head.data(), "{TYPE:", 6) != 0)
        return false;

    fm.detectedFileType = "Rohde & Schwarz waveform (WV)";
    std::string type;
    uint64_t samples = 0;
    bool haveSamples = false;
    uint64_t pos = 0;
    const size_t kMaxTagText = 1 << 16;

    while (pos < fileSize) {
        Bytes b = ReadAt(f, pos, 256);
        size_t i = 0;
        while (i < b.size() && std::isspace(b[i])) i++;
        if (i == b.size() || b[i] != '{') break;
        size_t colon = i + 1;
        while (colon < b.size() && b[colon] != ':' && b[colon] != '}') colon++;
        if (colon == b.size() || b[colon] != ':') break;
        std::string name(b.begin() + i + 1, b.begin() + colon);
        uint64_t afterColon = pos + colon + 1;

        // Binary tags: NAME-<len>:#<len-1 bytes>  (WAVEFORM, EMPTYTAG, ...)
        const size_t dash = name.rfind('-');
        const std::string base = Trim(name.substr(0, dash));
        const bool binary = dash != std::string::npos && dash + 1 < name.size() &&
            std::all_of(name.begin() + dash + 1, name.end(), [](unsigned char c) { return std::isdigit(c); });
        if (binary) {
            uint64_t len = std::strtoull(name.c_str() + dash + 1, nullptr, 10);
            Bytes w = ReadAt(f, afterColon, 16);
            size_t k = 0;
            while (k < w.size() && w[k] == ' ') k++;
            if (k == w.size() || w[k] != '#' || len == 0) {
                fm.headerError = "Malformed " + base + " tag in WV header";
                return true;
            }
            const uint64_t hash = afterColon + k;
            if (base == "WAVEFORM") {
                fm.dataOffset = hash + 1;
                fm.dataLength = len - 1;
                if (fm.dataOffset + fm.dataLength > fileSize) {
                    fm.metadata.push_back({"Warning", "file is shorter than the WAVEFORM tag says"});
                    fm.dataLength = fileSize - std::min(fileSize, fm.dataOffset);
                }
                SetType(fm, COMPLEX_INT16_LITTLE_ENDIAN);
                break; // everything we need comes before the waveform
            }
            pos = hash + len; // the length runs up to, not including, the closing brace
            Bytes close = ReadAt(f, pos, 1);
            if (!close.empty() && close[0] == '}') pos++;
            continue;
        }

        // Text tag: read up to the closing brace
        Bytes t = ReadAt(f, afterColon, kMaxTagText);
        auto close = std::find(t.begin(), t.end(), '}');
        if (close == t.end()) break;
        std::string value = Trim(std::string(t.begin(), close));
        pos = afterColon + static_cast<uint64_t>(close - t.begin()) + 1;
        name = Trim(name);

        if (name == "TYPE") {
            type = value; // "SMU-WV,<checksum>"; the checksum gets its own line below
            fm.metadata.push_back({"Type", Trim(value.substr(0, value.find(',')))});
        } else if (name == "CLOCK") {
            double rate;
            if (ParseDouble(value, rate) && rate > 0) fm.sampleRate = rate;
            fm.metadata.push_back({"Clock (Hz)", value});
        } else if (name == "SAMPLES") {
            haveSamples = true;
            samples = std::strtoull(value.c_str(), nullptr, 10);
            fm.metadata.push_back({"Samples", value});
        } else if (name == "LEVEL OFFS") {
            // RMS offset, peak offset (dB below full scale)
            const size_t comma = value.find(',');
            if (comma != std::string::npos)
                fm.metadata.push_back({"Level offset (dB)", "RMS " + Trim(value.substr(0, comma)) + ", peak " + Trim(value.substr(comma + 1))});
            else
                fm.metadata.push_back({"Level offset (dB)", value});
        } else {
            std::string label = name;
            std::transform(label.begin() + std::min<size_t>(1, label.size()), label.end(), label.begin() + std::min<size_t>(1, label.size()),
                           [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
            if (value.size() > 200) value = value.substr(0, 200) + "...";
            fm.metadata.push_back({label, value});
        }
    }

    if (fm.dataLength == 0 && fm.headerError.empty()) {
        fm.headerError = type.find("SMU-WV") == std::string::npos
            ? "Unsupported WV variant (TYPE: " + type + "); no unencrypted WAVEFORM tag"
            : "No WAVEFORM tag found in WV file";
        return true;
    }

    const uint64_t count = fm.dataLength / 4;
    if (haveSamples && samples != count)
        fm.metadata.push_back({"Warning", "SAMPLES says " + std::to_string(samples) + ", waveform holds " + std::to_string(count)});

    // Checksum: XOR of every 32-bit I/Q word, seeded with 0xA50F74FF
    const size_t comma = type.find(',');
    const uint32_t stated = comma == std::string::npos ? 0u
        : static_cast<uint32_t>(std::strtoull(type.c_str() + comma + 1, nullptr, 10));
    if (stated == 0) {
        fm.metadata.push_back({"Checksum", "not set"});
    } else {
        uint32_t x = 0xA50F74FFu;
        const size_t chunk = 1 << 20;
        for (uint64_t at = 0; at < count * 4; at += chunk) {
            Bytes d = ReadAt(f, fm.dataOffset + at, static_cast<size_t>(std::min<uint64_t>(chunk, count * 4 - at)));
            for (size_t k = 0; k + 4 <= d.size(); k += 4) x ^= LE32(&d[k]);
        }
        fm.metadata.push_back({"Checksum", x == stated ? "OK" : "MISMATCH (file damaged?)"});
    }
    return true;
}

// ---------------------------------------------------------------------------
// NumPy .npy
// ---------------------------------------------------------------------------
struct NpyArray {
    std::string descr;
    bool fortran = false;
    std::vector<uint64_t> shape;
    uint64_t dataOffset = 0;   // absolute, in the file
    std::string error;

    uint64_t Elements() const {
        uint64_t n = 1;
        for (uint64_t d : shape) n *= d;
        return n;
    }
    std::string ShapeString() const {
        std::string s = "(";
        for (size_t i = 0; i < shape.size(); i++) s += (i ? ", " : "") + std::to_string(shape[i]);
        return s + (shape.size() == 1 ? ",)" : ")");
    }
};

/** Parse an .npy header that starts at offset 'at' in the file. */
bool ParseNpyHeader(std::ifstream &f, uint64_t at, NpyArray &a)
{
    Bytes h = ReadAt(f, at, 12);
    if (h.size() < 10 || std::memcmp(h.data(), "\x93NUMPY", 6) != 0)
        return false;
    const int major = h[6];
    uint64_t hdrLen, hdrStart;
    if (major == 1) { hdrLen = LE16(&h[8]); hdrStart = at + 10; }
    else if (h.size() >= 12) { hdrLen = LE32(&h[8]); hdrStart = at + 12; }
    else return false;
    if (hdrLen > (1u << 20)) { a.error = "NPY header too large"; return true; }

    Bytes d = ReadAt(f, hdrStart, static_cast<size_t>(hdrLen));
    const std::string dict(d.begin(), d.end());
    std::smatch m;
    if (std::regex_search(dict, m, std::regex("'descr'\\s*:\\s*'([^']*)'")))
        a.descr = m[1];
    else
        a.error = "Structured NumPy dtypes are not supported";
    a.fortran = std::regex_search(dict, std::regex("'fortran_order'\\s*:\\s*True"));
    if (std::regex_search(dict, m, std::regex("'shape'\\s*:\\s*\\(([^)]*)\\)"))) {
        const std::string dims = m[1];
        std::regex num("\\d+");
        for (auto it = std::sregex_iterator(dims.begin(), dims.end(), num); it != std::sregex_iterator(); ++it)
            a.shape.push_back(std::strtoull(it->str().c_str(), nullptr, 10));
    }
    a.dataOffset = hdrStart + hdrLen;
    return true;
}

/** NumPy dtype string -> DataType of one element (UNKNOWN if not readable). */
DataType NpyType(const std::string &descr)
{
    static const std::pair<const char *, DataType> map[] = {
        {"<c8", COMPLEX_FLOAT32_BYTE_SWAPPED}, {">c8", COMPLEX_FLOAT32}, {"<c16", COMPLEX_DOUBLE},
        {"<f4", REAL_FLOAT32_BYTE_SWAPPED},    {">f4", REAL_FLOAT32},    {"<f8", REAL_DOUBLE},
        {"<i2", REAL_INT16_LITTLE_ENDIAN},     {">i2", REAL_INT16_BIG_ENDIAN},
        {"|i1", REAL_INT8},                    {"|u1", REAL_UINT8},
    };
    for (const auto &e : map)
        if (descr == e.first) return e.second;
    return UNKNOWN;
}

DataType ToComplex(DataType dt)
{
    switch (dt) {
        case REAL_DOUBLE: return COMPLEX_DOUBLE;
        case REAL_FLOAT32: return COMPLEX_FLOAT32;
        case REAL_FLOAT32_BYTE_SWAPPED: return COMPLEX_FLOAT32_BYTE_SWAPPED;
        case REAL_INT16_BIG_ENDIAN: return COMPLEX_INT16_BIG_ENDIAN;
        case REAL_INT16_LITTLE_ENDIAN: return COMPLEX_INT16_LITTLE_ENDIAN;
        case REAL_INT8: return COMPLEX_INT8;
        case REAL_UINT8: return COMPLEX_UINT8;
        default: return dt;
    }
}

/** Use array a as the signal. An (N, 2) array of real values is read as interleaved I/Q. */
void UseNpyArray(const NpyArray &a, FileInfo &fm)
{
    if (!a.error.empty()) { fm.headerError = a.error; return; }
    DataType dt = NpyType(a.descr);
    if (dt == UNKNOWN) { fm.headerError = "NumPy dtype '" + a.descr + "' is not supported"; return; }
    if (a.shape.size() >= 2 && a.fortran) { fm.headerError = "Fortran-ordered multi-dimensional arrays are not supported"; return; }

    if (!IsComplex(dt) && a.shape.size() >= 2 && a.shape.back() == 2) {
        dt = ToComplex(dt);
        fm.metadata.push_back({"Layout", "last axis of length 2 read as interleaved I/Q"});
    } else if (a.shape.size() >= 2) {
        fm.metadata.push_back({"Layout", "multi-dimensional array read flattened (row-major)"});
    }
    SetType(fm, dt);
    fm.dataOffset = a.dataOffset;
    fm.dataLength = a.Elements() * getDataTypeByteSize(NpyType(a.descr)); // element count x element size
    if (fm.dataLength == 0) fm.headerError = "The array is empty";
}

bool ReadNpy(std::ifstream &f, FileInfo &fm)
{
    NpyArray a;
    if (!ParseNpyHeader(f, 0, a))
        return false;
    fm.detectedFileType = "NumPy array (NPY)";
    fm.metadata.push_back({"Array", a.descr + " " + a.ShapeString()});
    UseNpyArray(a, fm);
    return true;
}

// ---------------------------------------------------------------------------
// NumPy .npz (zip archive of .npy members)
// ---------------------------------------------------------------------------
struct ZipMember {
    std::string name;
    uint16_t method = 0;       // 0 = stored, 8 = deflate
    uint64_t localHeader = 0;
};

/** Read a scalar value from a stored .npy member (for sample-rate fields). */
bool ReadNpyScalar(std::ifstream &f, const NpyArray &a, double &out)
{
    if (!a.error.empty() || a.Elements() != 1) return false;
    Bytes b = ReadAt(f, a.dataOffset, 8);
    const std::string &t = a.descr;
    if (t.size() < 3 || t[0] == '>') return false;
    if (t.substr(1) == "f8" && b.size() >= 8) { uint64_t u = LE64(b.data()); double d; std::memcpy(&d, &u, 8); out = d; return true; }
    if (t.substr(1) == "f4" && b.size() >= 4) { uint32_t u = LE32(b.data()); float d; std::memcpy(&d, &u, 4); out = d; return true; }
    if (t.substr(1) == "i8" && b.size() >= 8) { out = static_cast<double>(static_cast<int64_t>(LE64(b.data()))); return true; }
    if (t.substr(1) == "u8" && b.size() >= 8) { out = static_cast<double>(LE64(b.data())); return true; }
    if (t.substr(1) == "i4" && b.size() >= 4) { out = static_cast<double>(static_cast<int32_t>(LE32(b.data()))); return true; }
    if (t.substr(1) == "u4" && b.size() >= 4) { out = static_cast<double>(LE32(b.data())); return true; }
    return false;
}

bool ReadNpz(std::ifstream &f, uint64_t fileSize, FileInfo &fm)
{
    Bytes head = ReadAt(f, 0, 4);
    if (head.size() < 4 || std::memcmp(head.data(), "PK\x03\x04", 4) != 0)
        return false;

    // End of central directory: in the last 64 KiB + 22 bytes
    const uint64_t tailLen = std::min<uint64_t>(fileSize, 65557);
    Bytes tail = ReadAt(f, fileSize - tailLen, static_cast<size_t>(tailLen));
    if (tail.size() < 22)
        return false;
    size_t eocd = std::string::npos;
    for (size_t i = tail.size() - 22; i != static_cast<size_t>(-1); i--)
        if (std::memcmp(&tail[i], "PK\x05\x06", 4) == 0) { eocd = i; break; }
    if (eocd == std::string::npos)
        return false; // a zip without a directory: not something we know

    fm.detectedFileType = "NumPy archive (NPZ)";
    uint64_t entries = LE16(&tail[eocd + 10]);
    uint64_t cdOffset = LE32(&tail[eocd + 16]);
    if ((entries == 0xFFFF || cdOffset == 0xFFFFFFFF) && eocd >= 20 && std::memcmp(&tail[eocd - 20], "PK\x06\x07", 4) == 0) {
        Bytes z = ReadAt(f, LE64(&tail[eocd - 20 + 8]), 56);
        if (z.size() >= 56 && std::memcmp(z.data(), "PK\x06\x06", 4) == 0) {
            entries = LE64(&z[32]);
            cdOffset = LE64(&z[48]);
        }
    }

    std::vector<ZipMember> members;
    uint64_t pos = cdOffset;
    for (uint64_t e = 0; e < entries && e < 10000; e++) {
        Bytes c = ReadAt(f, pos, 46);
        if (c.size() < 46 || std::memcmp(c.data(), "PK\x01\x02", 4) != 0) break;
        ZipMember m;
        m.method = LE16(&c[10]);
        const uint32_t compSize = LE32(&c[20]), uncompSize = LE32(&c[24]);
        const uint16_t nameLen = LE16(&c[28]), extraLen = LE16(&c[30]), commentLen = LE16(&c[32]);
        m.localHeader = LE32(&c[42]);
        Bytes ne = ReadAt(f, pos + 46, nameLen + extraLen);
        if (ne.size() < size_t(nameLen) + extraLen) break;
        m.name.assign(ne.begin(), ne.begin() + nameLen);
        if (m.localHeader == 0xFFFFFFFF) {
            // zip64 extra field (id 1): the 64-bit values present are in order
            // uncompressed size, compressed size, local header offset
            for (size_t x = nameLen; x + 4 <= ne.size();) {
                const uint16_t id = LE16(&ne[x]), sz = LE16(&ne[x + 2]);
                if (id == 1) {
                    size_t v = x + 4;
                    if (uncompSize == 0xFFFFFFFF) v += 8;
                    if (compSize == 0xFFFFFFFF) v += 8;
                    if (v + 8 <= x + 4 + sz && v + 8 <= ne.size()) m.localHeader = LE64(&ne[v]);
                }
                x += 4 + sz;
            }
        }
        members.push_back(m);
        pos += 46 + nameLen + extraLen + commentLen;
    }

    // Parse the .npy header of each stored member
    const NpyArray *best = nullptr;
    std::vector<std::pair<ZipMember, NpyArray>> arrays;
    bool compressed = false;
    for (const ZipMember &m : members) {
        Bytes l = ReadAt(f, m.localHeader, 30);
        if (l.size() < 30 || std::memcmp(l.data(), "PK\x03\x04", 4) != 0) continue;
        const uint64_t data = m.localHeader + 30 + LE16(&l[26]) + LE16(&l[28]);
        NpyArray a;
        if (m.method != 0) {
            compressed = true;
            fm.metadata.push_back({m.name, "compressed (cannot be read)"});
            continue;
        }
        if (!ParseNpyHeader(f, data, a)) continue;
        std::string desc = a.descr + " " + a.ShapeString();
        double scalar;
        if (a.Elements() == 1 && ReadNpyScalar(f, a, scalar)) {
            std::ostringstream os;
            os.imbue(std::locale::classic());
            os << " = " << scalar;
            desc += os.str();
        }
        fm.metadata.push_back({m.name, desc});
        arrays.push_back({m, a});
    }

    // Scalars that name the sample rate or centre frequency
    std::string signalName;
    for (const auto &ma : arrays) {
        std::string n = ma.first.name;
        if (n.size() > 4 && n.substr(n.size() - 4) == ".npy") n.resize(n.size() - 4);
        std::string lower = n;
        std::transform(lower.begin(), lower.end(), lower.begin(), [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        double v;
        if (ma.second.Elements() == 1 && ReadNpyScalar(f, ma.second, v)) {
            static const char *rateNames[] = {"fs", "sample_rate", "samplerate", "samp_rate", "sampling_rate", "rate", "sr"};
            static const char *freqNames[] = {"fc", "center_freq", "centre_freq", "center_frequency", "frequency", "freq", "f0"};
            for (const char *r : rateNames) if (lower == r && v > 0) fm.sampleRate = v;
            for (const char *r : freqNames) if (lower == r) fm.frequency = v;
            continue;
        }
        if (best == nullptr || ma.second.Elements() > best->Elements()) {
            best = &ma.second;
            signalName = n;
        }
    }

    if (best == nullptr) {
        fm.headerError = compressed
            ? "NPZ members are compressed (np.savez_compressed); save with np.savez to open them here"
            : "No readable array found in the NPZ archive";
        return true;
    }
    fm.metadata.insert(fm.metadata.begin(), {"Signal", signalName + (arrays.size() > 1 ? " (largest array)" : "")});
    UseNpyArray(*best, fm);
    return true;
}

} // namespace

bool ReadFileHeader(const std::string &filename, FileInfo &fm)
{
    std::ifstream f(filename, std::ios::in | std::ios::binary | std::ios::ate);
    if (!f.is_open())
        return false;
    const std::streamoff end = f.tellg();
    if (end <= 0)
        return false;
    const uint64_t fileSize = static_cast<uint64_t>(end);

    FileInfo r = fm;
    r.filename = filename;
    r.dataOffset = 0;
    r.dataLength = 0;
    r.metadata.clear();
    r.headerError.clear();

    if (ReadWv(f, fileSize, r) || ReadNpy(f, r) || ReadNpz(f, fileSize, r)) {
        if (!r.headerError.empty()) r.supportedFormat = false;
        fm = r;
        return true;
    }
    return false;
}
