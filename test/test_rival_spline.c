// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Catmull-Rom paths against three.js's CatmullRomCurve3, run under Node by
// tools/oracle/rivals.mjs: uniform, centripetal and chordal, through
// points evenly spaced in the curve's parameter, the ends reflected as
// both reflect them. A path of the same points at offsets k / (n - 1),
// each segment Catmull-Rom and linear in time, samples as three.js's
// getPoint to rounding, scaled by the points' extent.

#include "test_harness.h"

#include "maul-tween/path.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct RivalSpline
{
    double alpha;
    int count;
    double points[6][3];
    double samples[101][3];
} RivalSpline;

#include "generated/rival_spline.h"

static void TestSplines(void)
{
    uint32_t count = (uint32_t)(sizeof s_rivalSplines / sizeof s_rivalSplines[0]);
    int within = 0;
    for (uint32_t c = 0; c < count; ++c)
    {
        const RivalSpline* r = &s_rivalSplines[c];
        mtwnKeyframe keys[6];
        memset(keys, 0, sizeof keys);
        double scale = 0.0;
        for (int k = 0; k < r->count; ++k)
        {
            keys[k].value = (mtwnVec4){(float)r->points[k][0], (float)r->points[k][1],
                                       (float)r->points[k][2], 0.0f};
            keys[k].offset = (double)k / (double)(r->count - 1);
            keys[k].easing = mtwnMakeLinearEasing();
            keys[k].kind = mtwn_segmentCatmullRom;
            for (int i = 0; i < 3; ++i)
            {
                scale = fmax(scale, fabs(r->points[k][i]));
            }
        }
        mtwnPath path;
        CHECK(mtwnMakePath(keys, (uint32_t)r->count, 3, r->alpha, NULL, &path) == mtwn_success,
              "a path");
        bool ok = true;
        for (int i = 0; i <= 100; ++i)
        {
            double value[4] = {0.0, 0.0, 0.0, 0.0};
            CHECK(mtwnSamplePath(&path, i / 100.0, value, NULL) == mtwn_success, "a sample");
            for (int axis = 0; axis < 3; ++axis)
            {
                ok = ok && fabs(value[axis] - r->samples[i][axis]) <= 64.0 * DBL_EPSILON * scale;
            }
        }
        within += ok;
    }
    CHECK(count == 15, "every spline the oracle wrote");
    CHECK(within == (int)count, "within 64 ulps of the points' extent of three.js's");
}

int main(void)
{
    TestSplines();
    return s_failures == 0 ? 0 : 1;
}
