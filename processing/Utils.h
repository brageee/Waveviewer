#pragma once

#include <vector>
#include <complex>
#include <math.h>

#include "lttb.hpp"

using namespace std;

namespace processing::utils
{
    struct ExamplePoint {
        float x;
        float y;
    };

    using PointLttb = LargestTriangleThreeBuckets<ExamplePoint, float, &ExamplePoint::x, &ExamplePoint::y>;

    /** Unique (per process) id for sample sources; never returns the same value twice. */
    unsigned int GetRandomUInt();

    struct DataPoint {
        float x;
        float y;
    };
}
