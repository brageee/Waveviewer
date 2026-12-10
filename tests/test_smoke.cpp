#include <doctest/doctest.h>
#include "DataTypes.h"

TEST_CASE("smoke: core library links") {
    CHECK(getDataTypeByteSize(DataType::COMPLEX_FLOAT32) == 8);
}
