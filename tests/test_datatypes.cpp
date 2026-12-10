#include <doctest/doctest.h>
#include "DataTypes.h"

TEST_CASE("getDataTypeByteSize matches the on-disk sample size")
{
    CHECK(getDataTypeByteSize(COMPLEX_DOUBLE) == 16);   // used to fall through to 4
    CHECK(getDataTypeByteSize(REAL_DOUBLE) == 8);       // used to fall through to 4
    CHECK(getDataTypeByteSize(COMPLEX_FLOAT32) == 8);
    CHECK(getDataTypeByteSize(COMPLEX_FLOAT32_BYTE_SWAPPED) == 8);
    CHECK(getDataTypeByteSize(COMPLEX_INT16_BIG_ENDIAN) == 4);
    CHECK(getDataTypeByteSize(COMPLEX_INT16_LITTLE_ENDIAN) == 4);
    CHECK(getDataTypeByteSize(COMPLEX_INT8) == 2);
    CHECK(getDataTypeByteSize(COMPLEX_UINT8) == 2);
    CHECK(getDataTypeByteSize(REAL_FLOAT32) == 4);
    CHECK(getDataTypeByteSize(REAL_INT16_LITTLE_ENDIAN) == 2);
    CHECK(getDataTypeByteSize(REAL_INT8) == 1);
    CHECK(getDataTypeByteSize(REAL_UINT8) == 1);
}

TEST_CASE("IsComplex")
{
    for (DataType dt : {COMPLEX_DOUBLE, COMPLEX_FLOAT32, COMPLEX_FLOAT32_BYTE_SWAPPED, COMPLEX_INT16_BIG_ENDIAN,
                        COMPLEX_INT16_LITTLE_ENDIAN, COMPLEX_INT8, COMPLEX_UINT8})
        CHECK(IsComplex(dt));
    for (DataType dt : {REAL_DOUBLE, REAL_FLOAT32, REAL_FLOAT32_BYTE_SWAPPED, REAL_INT16_BIG_ENDIAN,
                        REAL_INT16_LITTLE_ENDIAN, REAL_INT8, REAL_UINT8, UNKNOWN})
        CHECK_FALSE(IsComplex(dt));
}

TEST_CASE("FileConfigureToDataType follows the file dialog choices")
{
    // (realOrComplex, sampleType, endianness): 0 = complex/int8/little endian
    CHECK(FileConfigureToDataType(0, 0, 0) == COMPLEX_INT8);
    CHECK(FileConfigureToDataType(0, 1, 0) == COMPLEX_INT16_LITTLE_ENDIAN);
    CHECK(FileConfigureToDataType(0, 1, 1) == COMPLEX_INT16_BIG_ENDIAN);
    CHECK(FileConfigureToDataType(0, 2, 0) == COMPLEX_FLOAT32_BYTE_SWAPPED); // little endian float
    CHECK(FileConfigureToDataType(0, 2, 1) == COMPLEX_FLOAT32);              // big endian float
    CHECK(FileConfigureToDataType(1, 2, 0) == REAL_FLOAT32_BYTE_SWAPPED);
    CHECK(FileConfigureToDataType(1, 2, 1) == REAL_FLOAT32);
    CHECK(FileConfigureToDataType(0, 9, 0) == UNKNOWN);
}

TEST_CASE("StringToDataType tolerates quotes and empty strings")
{
    CHECK(StringToDataType("\"complexint8\"") == COMPLEX_INT8);
    CHECK(StringToDataType("realfloat32") == REAL_FLOAT32);
    CHECK(StringToDataType("") == UNKNOWN);   // used to call front() on an empty string
    CHECK(StringToDataType("\"") == UNKNOWN);
}

TEST_CASE("Integer formats map their full range to +-1 (0 dBFS)")
{
    CHECK(-128 * kS8F32 == -1.0f);
    CHECK(127 * kS8F32 == doctest::Approx(1.0).epsilon(0.01));
    CHECK(-32768 * kS16F32 == -1.0f);
    CHECK(32767 * kS16F32 == doctest::Approx(1.0).epsilon(0.001));
}
