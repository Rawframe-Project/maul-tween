// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Monotone paths against d3-shape's curveMonotoneX, run under Node by
// tools/oracle/rivals.mjs: Steffen's slopes between keyframes, d3's
// one-sided slope at the ends. d3 draws each segment as a cubic Bezier
// whose x controls lie at its thirds, so x moves linearly in the Bezier's
// parameter; a path of the same points, offsets the x and values the y,
// each segment monotone and linear in time, samples as that Bezier's y at
// the same x, to rounding scaled by the values' extent. Two points are a
// line in both.

#include "test_harness.h"

#include "maul-tween/path.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct RivalMonotone
{
    int count;
    int segments;
    double points[7][2];
    // Each segment's x1, y1, x2, y2.
    double controls[6][4];
} RivalMonotone;

#include "generated/rival_monotone.h"

// The y of segment i's Bezier at its parameter t, in long double.
static double BezierY(const RivalMonotone* r, int i, long double t)
{
    long double y0 = (long double)r->points[i][1];
    long double y3 = (long double)r->points[i + 1][1];
    if (r->segments == 0)
    {
        return (double)(y0 + (y3 - y0) * t);
    }
    long double y1 = (long double)r->controls[i][1];
    long double y2 = (long double)r->controls[i][3];
    long double s = 1.0L - t;
    return (double)(s * s * s * y0 + 3.0L * s * s * t * y1 + 3.0L * s * t * t * y2 +
                    t * t * t * y3);
}

static void TestMonotones(void)
{
    uint32_t count = (uint32_t)(sizeof s_rivalMonotones / sizeof s_rivalMonotones[0]);
    int within = 0;
    int thirds = 0;
    for (uint32_t c = 0; c < count; ++c)
    {
        const RivalMonotone* r = &s_rivalMonotones[c];
        mtwnKeyframe keys[7];
        memset(keys, 0, sizeof keys);
        double scale = 0.0;
        for (int k = 0; k < r->count; ++k)
        {
            keys[k].value.x = (float)r->points[k][1];
            keys[k].offset = r->points[k][0];
            keys[k].easing = mtwnMakeLinearEasing();
            keys[k].kind = mtwn_segmentMonotone;
            scale = fmax(scale, fabs(r->points[k][1]));
        }
        // d3's x controls at each segment's thirds, as the comparison takes
        // them.
        bool third = true;
        for (int i = 0; i < r->segments; ++i)
        {
            double x0 = r->points[i][0];
            double dx = r->points[i + 1][0] - x0;
            third = third && fabs(r->controls[i][0] - (x0 + dx / 3.0)) <= 4.0 * DBL_EPSILON &&
                    fabs(r->controls[i][2] - (x0 + 2.0 * dx / 3.0)) <= 4.0 * DBL_EPSILON;
        }
        thirds += third;
        mtwnPath path;
        CHECK(mtwnMakePath(keys, (uint32_t)r->count, 1, 0.5, NULL, &path) == mtwn_success,
              "a path");
        bool ok = true;
        for (int i = 0; i + 1 < r->count; ++i)
        {
            double x0 = r->points[i][0];
            double dx = r->points[i + 1][0] - x0;
            for (int step = 0; step <= 8; ++step)
            {
                long double t = (long double)step / 8.0L;
                double value[4] = {0.0, 0.0, 0.0, 0.0};
                CHECK(mtwnSamplePath(&path, x0 + (double)t * dx, value, NULL) == mtwn_success,
                      "a sample");
                ok = ok && fabs(value[0] - BezierY(r, i, t)) <= 64.0 * DBL_EPSILON * scale;
            }
        }
        within += ok;
    }
    CHECK(count == 6, "every curve the oracle wrote");
    CHECK(thirds == (int)count, "d3's x controls at its segments' thirds");
    CHECK(within == (int)count, "within 64 ulps of the values' extent of d3's");
}

int main(void)
{
    TestMonotones();
    return s_failures == 0 ? 0 : 1;
}
