// Smoke test for dsp_common.h (Step 0): finite check and flush-to-zero.
#include "dsp_common.h"

#include <cmath>
#include <cstdio>
#include <limits>

using namespace aether;

static int failures = 0;

#define CHECK(cond)                                              \
    do                                                           \
    {                                                            \
        if(!(cond))                                              \
        {                                                        \
            std::printf("FAIL %s:%d  %s\n", __FILE__, __LINE__, #cond); \
            failures++;                                          \
        }                                                        \
    } while(0)

int main()
{
    CHECK(IsFinite(0.f));
    CHECK(IsFinite(-1.5e30f));
    CHECK(IsFinite(std::numeric_limits<float>::denorm_min()));
    CHECK(!IsFinite(std::numeric_limits<float>::infinity()));
    CHECK(!IsFinite(-std::numeric_limits<float>::infinity()));
    CHECK(!IsFinite(std::numeric_limits<float>::quiet_NaN()));

    EnableDesktopFlushToZero();
    volatile float tiny = std::numeric_limits<float>::min(); // smallest normal
    volatile float half = 0.5f;
    const float    sub  = tiny * half; // would be subnormal without FTZ
#if defined(__x86_64__) || defined(__aarch64__)
    CHECK(sub == 0.f);
#else
    (void)sub;
#endif

    CHECK(Clamp(2.f, -1.f, 1.f) == 1.f);
    CHECK(Lerp(1.f, 3.f, 0.5f) == 2.f);

    if(failures == 0)
        std::printf("test_common: all checks passed\n");
    return failures == 0 ? 0 : 1;
}
