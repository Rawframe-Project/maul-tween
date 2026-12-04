// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Zoom mixes against d3-interpolate's interpolateZoom, run under Node by
// tools/oracle/rivals.mjs: van Wijk and Nuij's path between views at a
// rho, pans with and without zooms, zooms with no pan, either way. Both
// follow the paper; d3 computes r_i = log(sqrt(b_i^2 + 1) - b_i) as the
// paper writes it, which for b_i well above 1 cancels, losing about
// 2 b_i^2 ulps of r_i, and Maul Tween does not (its exactness is checked
// against a 60-digit oracle in test_scale). So each view agrees within
// 64 ulps plus d3's 4 b^2, b the larger of the two, of the views' scale.
// d3's duration, S rho / sqrt(2) seconds, agrees with the length the
// same way, but for a zoom in with no pan, where d3's S is log(w1 / w0)
// / rho and so negative.

#include "test_harness.h"

#include "maul-tween/interpolate.h"

#include <float.h>
#include <math.h>
#include <stdint.h>

typedef struct RivalZoom
{
    // Center x, y and width.
    double from[3];
    double to[3];
    double rho;
    double duration;
    double views[21][3];
} RivalZoom;

#include "generated/rival_zoom.h"

// The larger of the paper's b_0 and b_1, 0 with no pan.
static double LargerB(const RivalZoom* z)
{
    double dx = z->to[0] - z->from[0];
    double dy = z->to[1] - z->from[1];
    double d = sqrt(dx * dx + dy * dy);
    if (d == 0.0)
    {
        return 0.0;
    }
    double w0 = z->from[2];
    double w1 = z->to[2];
    double rr = z->rho * z->rho;
    double b0 = (w1 * w1 - w0 * w0 + rr * rr * d * d) / (2.0 * w0 * rr * d);
    double b1 = (w1 * w1 - w0 * w0 - rr * rr * d * d) / (2.0 * w1 * rr * d);
    return fmax(b0, b1);
}

static void TestZooms(void)
{
    uint32_t count = (uint32_t)(sizeof s_rivalZooms / sizeof s_rivalZooms[0]);
    int within = 0;
    int lengths = 0;
    int negative = 0;
    for (uint32_t c = 0; c < count; ++c)
    {
        const RivalZoom* z = &s_rivalZooms[c];
        mtwnZoomView from = {z->from[0], z->from[1], z->from[2]};
        mtwnZoomView to = {z->to[0], z->to[1], z->to[2]};
        mtwnZoomMix mix;
        CHECK(mtwnMakeZoomMix(from, to, z->rho, &mix) == mtwn_success, "a zoom");
        double scale =
            fabs(from.x) + fabs(from.y) + fabs(to.x) + fabs(to.y) + from.width + to.width;
        double b = LargerB(z);
        double bound = (64.0 + 4.0 * b * b) * DBL_EPSILON;
        bool ok = true;
        for (int i = 0; i <= 20; ++i)
        {
            mtwnZoomView view;
            CHECK(mtwnMixZoom(&mix, i / 20.0, &view) == mtwn_success, "a view");
            ok = ok && fabs(view.x - z->views[i][0]) <= bound * scale &&
                 fabs(view.y - z->views[i][1]) <= bound * scale &&
                 fabs(view.width - z->views[i][2]) <= bound * scale;
        }
        within += ok;
        double length = 0.0;
        CHECK(mtwnComputeZoomLength(&mix, &length) == mtwn_success, "a length");
        double seconds = length * z->rho / sqrt(2.0);
        lengths += fabs(fabs(z->duration) / 1000.0 - seconds) <= bound * seconds;
        // d3's sign: negative exactly for a zoom in with no pan.
        bool zoomIn = from.x == to.x && from.y == to.y && to.width < from.width;
        negative += (z->duration < 0.0) == zoomIn;
    }
    CHECK(count == 8, "every zoom the oracle wrote");
    CHECK(within == (int)count, "the views within d3's rounding of Maul Tween's");
    CHECK(lengths == (int)count, "d3's duration's size, S rho / sqrt(2) seconds, the length's");
    CHECK(negative == (int)count, "d3's duration negative just for a zoom in with no pan");
}

int main(void)
{
    TestZooms();
    return s_failures == 0 ? 0 : 1;
}
