#pragma once

#include <string>
#include "Structs.h"

/*
 * Content-based detection of container formats that carry their own metadata
 * and a header in front of the samples:
 *
 *   - Rohde & Schwarz waveform files (.wv, "{TYPE:SMU-WV,...}" tag header,
 *     interleaved int16 little-endian I/Q in the {WAVEFORM-n:#...} tag)
 *   - NumPy .npy arrays
 *   - NumPy .npz archives (np.savez; the members must be stored uncompressed)
 *
 * On recognition, fm gets detectedFileType, datatype (plus the matching
 * realOrComplex/sampleType/endianness), dataOffset/dataLength, the sample rate
 * when the file states it, and a list of metadata lines for display.
 * If the format is recognised but cannot be read, fm.headerError says why.
 *
 * Returns false (and leaves fm untouched) when the content is not one of the
 * formats above, so filename-based detection can take over.
 */
bool ReadFileHeader(const std::string &filename, FileInfo &fm);
