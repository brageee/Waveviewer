#include "InputSource.h"

#include <algorithm>
#include <cstring>

/*
 * Note on naming (kept for compatibility with saved settings / GUI code):
 *   *_FLOAT32_BYTE_SWAPPED  = little-endian IEEE float (native on x86/ARM)
 *   *_FLOAT32               = big-endian IEEE float
 * The int16 types say what they mean (LITTLE_ENDIAN / BIG_ENDIAN).
 */

namespace {

// ---------------------------------------------------------------------------
// Scalar decoders: raw bytes -> value
// ---------------------------------------------------------------------------
inline uint32_t LoadBE32(const uint8_t *p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | uint32_t(p[3]); }
inline uint32_t LoadLE32(const uint8_t *p) { return (uint32_t(p[3]) << 24) | (uint32_t(p[2]) << 16) | (uint32_t(p[1]) << 8) | uint32_t(p[0]); }
inline uint64_t LoadLE64(const uint8_t *p) { return (uint64_t(LoadLE32(p + 4)) << 32) | LoadLE32(p); }

inline float BitsToFloat(uint32_t u) { float f; std::memcpy(&f, &u, sizeof f); return f; }
inline double BitsToDouble(uint64_t u) { double d; std::memcpy(&d, &u, sizeof d); return d; }

inline float DecF32LE(const uint8_t *p) { return BitsToFloat(LoadLE32(p)); }
inline float DecF32BE(const uint8_t *p) { return BitsToFloat(LoadBE32(p)); }
inline float DecF64LE(const uint8_t *p) { return static_cast<float>(BitsToDouble(LoadLE64(p))); }
inline float DecI16LE(const uint8_t *p) { return static_cast<int16_t>(uint16_t(p[0]) | (uint16_t(p[1]) << 8)) * kS16F32; }
inline float DecI16BE(const uint8_t *p) { return static_cast<int16_t>((uint16_t(p[0]) << 8) | uint16_t(p[1])) * kS16F32; }
inline float DecI8(const uint8_t *p)    { return static_cast<int8_t>(p[0]) * kS8F32; }
inline float DecU8(const uint8_t *p)    { return (static_cast<float>(p[0]) - 127.4f) * kS8F32; }

using ScalarDecoder = float (*)(const uint8_t *);

template<typename T> struct ScalarsPerSample;
template<> struct ScalarsPerSample<float> { static constexpr size_t value = 1; };
template<> struct ScalarsPerSample<std::complex<float>> { static constexpr size_t value = 2; };

inline void DecodeSample(const uint8_t *p, size_t, ScalarDecoder decode, float &out) { out = decode(p); }
inline void DecodeSample(const uint8_t *p, size_t scalarBytes, ScalarDecoder decode, std::complex<float> &out) {
    out = { decode(p), decode(p + scalarBytes) };
}

// ---------------------------------------------------------------------------
// Generic block adapter: reads the whole range in one call, then decodes.
// Samples that cannot be read (truncated file) are returned as zeros.
// ---------------------------------------------------------------------------
template<typename T>
class BlockSampleAdapter : public SampleAdapter<T> {
public:
    BlockSampleAdapter(size_t scalarBytes, ScalarDecoder decode, uint64_t dataOffset)
        : scalarBytes(scalarBytes), decode(decode), dataOffset(dataOffset) {}

    size_t SampleSize() override { return scalarBytes * ScalarsPerSample<T>::value; }

    void CopyRange(std::ifstream &fileHandler, size_t start, size_t length, std::vector<T>* const dest) override {
        dest->assign(length, T(0));
        if (length == 0)
            return;
        const size_t sampleSize = SampleSize();
        buffer.resize(length * sampleSize);
        fileHandler.clear(); // a previous short read must not poison later reads
        fileHandler.seekg(static_cast<std::streamoff>(dataOffset) + static_cast<std::streamoff>(start) * static_cast<std::streamoff>(sampleSize), std::ios::beg);
        fileHandler.read(reinterpret_cast<char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
        const size_t samplesRead = static_cast<size_t>(fileHandler.gcount()) / sampleSize;
        fileHandler.clear();
        for (size_t i = 0; i < samplesRead; i++)
            DecodeSample(&buffer[i * sampleSize], scalarBytes, decode, (*dest)[i]);
    }

private:
    size_t scalarBytes;
    ScalarDecoder decode;
    uint64_t dataOffset;   // header bytes in front of the first sample
    std::vector<uint8_t> buffer;
};

/** Scalar (per I or Q component) layout of each supported on-disk format. */
bool ScalarFormat(DataType dt, size_t &bytes, ScalarDecoder &decode)
{
    switch (dt) {
        case COMPLEX_DOUBLE:
        case REAL_DOUBLE:                  bytes = 8; decode = DecF64LE; return true;
        case COMPLEX_FLOAT32_BYTE_SWAPPED:
        case REAL_FLOAT32_BYTE_SWAPPED:    bytes = 4; decode = DecF32LE; return true;
        case COMPLEX_FLOAT32:
        case REAL_FLOAT32:                 bytes = 4; decode = DecF32BE; return true;
        case COMPLEX_INT16_LITTLE_ENDIAN:
        case REAL_INT16_LITTLE_ENDIAN:     bytes = 2; decode = DecI16LE; return true;
        case COMPLEX_INT16_BIG_ENDIAN:
        case REAL_INT16_BIG_ENDIAN:        bytes = 2; decode = DecI16BE; return true;
        case COMPLEX_INT8:
        case REAL_INT8:                    bytes = 1; decode = DecI8;    return true;
        case COMPLEX_UINT8:
        case REAL_UINT8:                   bytes = 1; decode = DecU8;    return true;
        case UNKNOWN:                      break;
    }
    return false;
}

template<typename T> bool TypeMatches(DataType dt);
template<> bool TypeMatches<float>(DataType dt) { return !IsComplex(dt); }
template<> bool TypeMatches<std::complex<float>>(DataType dt) { return IsComplex(dt); }

} // namespace

template<typename T>
InputSource<T>::InputSource()
{
}

template<typename T>
InputSource<T>::~InputSource()
{
    Cleanup();
}

template<typename T>
void InputSource<T>::Cleanup()
{
    if (fileHandler.is_open())
        fileHandler.close();
    fileHandler.clear();
    sampleAdapter.reset();
    numSamples = 0;
}

template <typename T>
size_t InputSource<T>::OpenFile(FileInfo fileInfo)
{
    Cleanup();

    size_t scalarBytes = 0;
    ScalarDecoder decode = nullptr;
    if (!TypeMatches<T>(fileInfo.datatype) || !ScalarFormat(fileInfo.datatype, scalarBytes, decode)) {
        std::cerr << "InputSource: unsupported data type " << DataTypeToString(fileInfo.datatype) << std::endl;
        return 0;
    }

    fileHandler.open(fileInfo.filename, std::ios::in | std::ios::binary | std::ios::ate);
    if (!fileHandler.is_open()) {
        std::cerr << "InputSource: could not open '" << fileInfo.filename << "'" << std::endl;
        return 0;
    }
    const std::streamoff fileSize = fileHandler.tellg();
    if (fileSize < 0) {
        Cleanup();
        return 0;
    }

    // Container formats (WV, NPY, NPZ) put a header in front of the samples
    // and may have trailing bytes after them.
    const uint64_t size = static_cast<uint64_t>(fileSize);
    uint64_t dataBytes = size > fileInfo.dataOffset ? size - fileInfo.dataOffset : 0;
    if (fileInfo.dataLength > 0)
        dataBytes = std::min(dataBytes, fileInfo.dataLength);

    sampleAdapter = std::make_unique<BlockSampleAdapter<T>>(scalarBytes, decode, fileInfo.dataOffset);
    numSamples = static_cast<size_t>(dataBytes / sampleAdapter->SampleSize());
    return static_cast<size_t>(fileSize);
}

template <typename T>
std::unique_ptr<std::vector<T>> InputSource<T>::GetSamples(size_t start, size_t length)
{
    if (sampleAdapter == nullptr || !fileHandler.is_open())
        return nullptr;

    if (start > numSamples || length > numSamples - start)
        return nullptr;

    auto dest = std::make_unique<std::vector<T>>();
    sampleAdapter->CopyRange(fileHandler, start, length, dest.get());
    return dest;
}

template class InputSource<std::complex<float>>;
template class InputSource<float>;
