#include "Utils.h"

#include <atomic>

namespace processing::utils
{
    unsigned int GetRandomUInt()
    {
        // Previously a freshly seeded random engine per call, which returned
        // the same "random" id for sources created within one clock tick.
        static std::atomic<unsigned int> next{1};
        return next.fetch_add(1);
    }
}
