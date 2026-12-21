// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Sampling: even tables are the easing rounded to
// float, and a fitted linear() stays within its tolerance of the easing
// on a grid of 100,001 progresses the fit never probed, read through the
// library's own linear().

#include "test_harness.h"
#include "test_values.h"

#include "maul-tween/easing.h"
#include "maul-tween/sample.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

enum
{
    s_capacity = 4096,
    s_grid = 100000,
};

static mtwnLinearPoint s_points[s_capacity];

static void TestEvenTables(void)
{
    mtwnEasing quad;
    CHECK(mtwnMakePowerEasing(mtwn_easeIn, 2.0, &quad) == mtwn_success, "quad");
    float values[6];
    values[5] = -7.0f;
    CHECK(mtwnSampleEasingTable(&quad, 5, values) == mtwn_success, "sampled");
    CHECK(values[0] == 0.0f && values[1] == 0.0625f && values[2] == 0.25f && values[3] == 0.5625f &&
              values[4] == 1.0f,
          "p^2 at quarters");
    CHECK(values[5] == -7.0f, "nothing written past the count");
    // Outside the before phase: a jump at the start is taken at 0.
    mtwnEasing steps;
    CHECK(mtwnMakeStepsEasing(4, mtwn_jumpStart, &steps) == mtwn_success, "steps");
    CHECK(mtwnSampleEasingTable(&steps, 5, values) == mtwn_success && values[0] == 0.25f &&
              values[1] == 0.5f && values[2] == 0.75f && values[3] == 1.0f && values[4] == 1.0f,
          "jump-start steps from their first step");
    mtwnEasing elastic;
    CHECK(mtwnMakeElasticEasing(mtwn_easeOut, 1.0, 0.3, &elastic) == mtwn_success, "elastic");
    float table[257];
    CHECK(mtwnSampleEasingTable(&elastic, 257, table) == mtwn_success, "sampled");
    int wrong = 0;
    for (int i = 0; i <= 256; ++i)
    {
        wrong += table[i] != (float)EaseAt(&elastic, (double)i / 256.0, false);
    }
    CHECK(wrong == 0 && table[0] == 0.0f && table[256] == 1.0f, "the easing, rounded to float");
    CHECK(mtwnSampleEasingTable(&quad, 2, values) == mtwn_success && values[0] == 0.0f &&
              values[1] == 1.0f,
          "two samples, the ends");
    // Past the floats' range, a sample is held at the largest finite float
    // of its sign; within it, it is rounded as it is.
    mtwnEasing far;
    CHECK(mtwnMakeCubicBezierEasing(0.5, 1e200, 0.5, 1.0, &far) == mtwn_success, "a far bezier");
    CHECK(mtwnSampleEasingTable(&far, 5, values) == mtwn_success && values[0] == 0.0f &&
              values[1] == FLT_MAX && values[2] == FLT_MAX && values[3] == FLT_MAX &&
              values[4] == 1.0f,
          "a bezier past the floats held at the largest");
    CHECK(mtwnMakeBackEasing(mtwn_easeIn, 1e100, &far) == mtwn_success, "a far back easing");
    CHECK(mtwnSampleEasingTable(&far, 5, values) == mtwn_success && values[1] == -FLT_MAX &&
              values[3] == -FLT_MAX && values[4] == 1.0f,
          "a back easing below the floats held at the lowest");
    static mtwnLinearPoint s_edge[2] = {{0.0, 0.0}, {1.0, 0x1.fffffefffffffp127}};
    CHECK(mtwnMakeLinearPointsEasing(s_edge, 2, &far) == mtwn_success, "linear() to the edge");
    CHECK(mtwnSampleEasingTable(&far, 2, values) == mtwn_success && values[1] == FLT_MAX,
          "a value just below the floats' rounding to infinity, rounded as it is");
    CHECK(mtwnSampleEasingTable(&quad, 1, values) == mtwn_errorInvalid, "one sample");
    CHECK(mtwnSampleEasingTable(NULL, 5, values) == mtwn_errorInvalid, "no easing");
    CHECK(mtwnSampleEasingTable(&quad, 5, NULL) == mtwn_errorInvalid, "no buffer");
}

// The largest error of the fitted points against the easing on the grid,
// and whether the points are in order, on the curve, from 0 to 1.
static double FitError(const mtwnEasing* easing, uint32_t count, bool* shapeOut)
{
    bool shape = count >= 2 && s_points[0].input == 0.0 && s_points[count - 1].input == 1.0;
    for (uint32_t i = 0; i < count; ++i)
    {
        shape = shape && s_points[i].output == EaseAt(easing, s_points[i].input, false);
        shape = shape && (i == 0 || s_points[i].input > s_points[i - 1].input);
    }
    *shapeOut = shape;
    mtwnEasing fitted;
    if (mtwnMakeLinearPointsEasing(s_points, count, &fitted) != mtwn_success)
    {
        *shapeOut = false;
        return HUGE_VAL;
    }
    double worst = 0.0;
    for (int i = 0; i <= s_grid; ++i)
    {
        double p = (double)i / s_grid;
        double error = fabs(EaseAt(&fitted, p, false) - EaseAt(easing, p, false));
        worst = error > worst ? error : worst;
    }
    return worst;
}

static void TestFitsWithinTolerance(void)
{
    mtwnEasing easings[7];
    int n = 0;
    bool made = mtwnMakePowerEasing(mtwn_easeIn, 2.0, &easings[n++]) == mtwn_success;
    made = made && mtwnMakeCssEasing(mtwn_cssEase, &easings[n++]) == mtwn_success;
    made = made && mtwnMakeElasticEasing(mtwn_easeOut, 1.0, 0.3, &easings[n++]) == mtwn_success;
    made =
        made && mtwnMakeBackEasing(mtwn_easeInOut, 1.70158 * 1.525, &easings[n++]) == mtwn_success;
    made = made &&
           mtwnMakePennerEasing(mtwn_easingBounce, mtwn_easeOut, &easings[n++]) == mtwn_success;
    made =
        made && mtwnMakePennerEasing(mtwn_easingCirc, mtwn_easeIn, &easings[n++]) == mtwn_success;
    made = made && mtwnMakeCubicBezierEasing(0.0, 1.0, 1.0, 0.0, &easings[n++]) == mtwn_success;
    CHECK(made, "the easings");
    static const double tolerances[] = {1e-2, 1e-3, 1e-4};
    for (int e = 0; e < n; ++e)
    {
        for (int t = 0; t < 3; ++t)
        {
            uint32_t count = 0;
            mtwnResult fit =
                mtwnFitLinearEasing(&easings[e], tolerances[t], s_points, s_capacity, &count);
            bool shape = false;
            double error = fit == mtwn_success ? FitError(&easings[e], count, &shape) : HUGE_VAL;
            if (!(error <= tolerances[t]) || !shape)
            {
                printf("  easing %d at %g: %u points, error %.3g\n", e, tolerances[t], count,
                       error);
            }
            CHECK(fit == mtwn_success && shape, "points in order on the curve, from 0 to 1");
            CHECK(error <= tolerances[t], "a fit within its tolerance between its probes too");
        }
    }
}

// A bump only the last probe of the first segment sees: on the chord
// everywhere but from 0.96 to 0.98, where 32/33 = 0.9697 lies.
static void TestFitLastProbe(void)
{
    static mtwnLinearPoint bump[5] = {
        {0.0, 0.0}, {0.96, 0.96}, {0.97, 1.5}, {0.98, 0.98}, {1.0, 1.0}};
    mtwnEasing easing;
    CHECK(mtwnMakeLinearPointsEasing(bump, 5, &easing) == mtwn_success, "a bump");
    uint32_t count = 0;
    CHECK(mtwnFitLinearEasing(&easing, 1e-3, s_points, s_capacity, &count) == mtwn_success,
          "fitted");
    bool shape = false;
    double error = FitError(&easing, count, &shape);
    CHECK(count > 2 && shape && error <= 1e-3, "the bump kept, within the tolerance");
}

static void TestFitCounts(void)
{
    uint32_t count = 0;
    mtwnEasing linear = mtwnMakeLinearEasing();
    CHECK(mtwnFitLinearEasing(&linear, 1e-6, s_points, s_capacity, &count) == mtwn_success &&
              count == 2,
          "linear is two points");
    mtwnEasing ease;
    CHECK(mtwnMakeCssEasing(mtwn_cssEase, &ease) == mtwn_success, "ease");
    CHECK(mtwnFitLinearEasing(&ease, 1e-3, NULL, 0, &count) == mtwn_errorCapacity && count > 2,
          "no buffer reports the count");
    uint32_t needed = count;
    mtwnLinearPoint guarded[65];
    guarded[needed - 1] = (mtwnLinearPoint){-7.0, -7.0};
    CHECK(needed <= 64 &&
              mtwnFitLinearEasing(&ease, 1e-3, guarded, needed - 1, &count) == mtwn_errorCapacity &&
              count == needed,
          "one short reports the same count");
    CHECK(guarded[needed - 1].input == -7.0 && guarded[needed - 1].output == -7.0,
          "and writes nothing past the capacity");
    mtwnLinearPoint exact[64];
    CHECK(needed <= 64 && mtwnFitLinearEasing(&ease, 1e-3, exact, needed, &count) == mtwn_success,
          "an exact buffer fits");
    CHECK(mtwnFitLinearEasing(&ease, 1e-3, s_points, s_capacity, &count) == mtwn_success,
          "a large one too");
    int wrong = 0;
    for (uint32_t i = 0; i < needed; ++i)
    {
        wrong += exact[i].input != s_points[i].input || exact[i].output != s_points[i].output;
    }
    CHECK(wrong == 0, "the same points whatever the capacity");
    // Refused for room, the buffer holds the fit's first points, as a
    // larger buffer starts.
    wrong = 0;
    for (uint32_t i = 0; i + 1 < needed; ++i)
    {
        wrong += guarded[i].input != exact[i].input || guarded[i].output != exact[i].output;
    }
    CHECK(wrong == 0, "one short holds the fit's first points");
    // Fewer points for a looser tolerance.
    uint32_t loose = 0;
    uint32_t tight = 0;
    CHECK(mtwnFitLinearEasing(&ease, 1e-2, NULL, 0, &loose) == mtwn_errorCapacity &&
              mtwnFitLinearEasing(&ease, 1e-4, NULL, 0, &tight) == mtwn_errorCapacity &&
              loose < needed && needed < tight,
          "the count grows as the tolerance shrinks");
    // A tolerance below the curve's rounding is never met: every segment
    // would go down to 2^-24, about 10^8 points; the fit stops at its
    // limit instead of working for minutes.
    count = 7;
    CHECK(mtwnFitLinearEasing(&ease, 1e-300, NULL, 0, &count) == mtwn_errorLimit && count == 0,
          "an unmeetable tolerance stops at the limit");
    CHECK(mtwnFitLinearEasing(&ease, 1e-300, s_points, s_capacity, &count) == mtwn_errorLimit,
          "whatever the capacity");
}

// A fit refused after it found points, at its limit, leaves the fit's
// first points, at most the capacity, as a larger buffer starts, and the
// rest as they were.
static void TestFitRefusedLate(void)
{
    mtwnEasing ease;
    CHECK(mtwnMakeCssEasing(mtwn_cssEase, &ease) == mtwn_success, "ease");
    uint32_t count = 7;
    CHECK(mtwnFitLinearEasing(&ease, 1e-300, s_points, s_capacity, &count) == mtwn_errorLimit &&
              count == 0,
          "an unmeetable tolerance stops at the limit, points found");
    mtwnLinearPoint few[8];
    memset(few, 0xAB, sizeof few);
    CHECK(mtwnFitLinearEasing(&ease, 1e-300, few, 4, &count) == mtwn_errorLimit,
          "with a small buffer too");
    CHECK(memcmp(few, s_points, 4 * sizeof few[0]) == 0, "its first points the larger buffer's");
    const unsigned char* rest = (const unsigned char*)&few[4];
    int touched = 0;
    for (size_t i = 0; i < 4 * sizeof few[0]; ++i)
    {
        touched += rest[i] != 0xAB;
    }
    CHECK(touched == 0, "and nothing past its capacity");
}

static void TestToleranceMetExactly(void)
{
    // The first segment's chord is y = x and its probes at k / 33, so the
    // worst miss is computable here exactly as the fit computes it; a
    // tolerance equal to it is met.
    mtwnEasing quad;
    CHECK(mtwnMakePowerEasing(mtwn_easeIn, 2.0, &quad) == mtwn_success, "quad");
    double worst = 0.0;
    for (int k = 1; k <= 32; ++k)
    {
        double share = (double)k / 33.0;
        double miss = fabs(EaseAt(&quad, share, false) - share);
        worst = miss > worst ? miss : worst;
    }
    uint32_t count = 0;
    CHECK(mtwnFitLinearEasing(&quad, worst, s_points, s_capacity, &count) == mtwn_success &&
              count == 2,
          "a miss equal to the tolerance is within it");
}

static double Jump(void* context, double progress)
{
    (void)context;
    return progress < 0.5 ? 0.0 : 1.0;
}

static void TestJumpsEnd(void)
{
    mtwnEasing jump;
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Jump, NULL, &jump) == mtwn_success, "jump");
    uint32_t count = 0;
    CHECK(mtwnFitLinearEasing(&jump, 1e-3, s_points, s_capacity, &count) == mtwn_success,
          "a jump is fitted");
    mtwnEasing fitted;
    CHECK(count < 300 && mtwnMakeLinearPointsEasing(s_points, count, &fitted) == mtwn_success,
          "in a bounded count");
    double worst = 0.0;
    for (int i = 0; i <= s_grid; ++i)
    {
        double p = (double)i / s_grid;
        if (fabs(p - 0.5) > 0x1.0p-24)
        {
            double error = fabs(EaseAt(&fitted, p, false) - Jump(NULL, p));
            worst = error > worst ? error : worst;
        }
    }
    CHECK(worst <= 1e-3, "within the tolerance away from the jump");
}

// Spikes to 1 at x_k = (28/33)^k, k from 1, and 0 elsewhere. The chord of
// [0, x_k] rises from 0 to 1, so its last probe misses most; held to the
// 28th, the split falls on x_(k+1), the probe's own point, each segment
// 28/33 of the one before: the deepest a fit goes.
enum
{
    s_chainLength = 110,
};

static double s_chain[s_chainLength];

static double Chain(void* context, double progress)
{
    (void)context;
    for (int k = 1; k < s_chainLength; ++k)
    {
        if (progress == s_chain[k])
        {
            return 1.0;
        }
    }
    return 0.0;
}

// The fit splits [0, x_(k-1)] while it is at least 2^-24 wide: x_101 is
// 2^-23.94 and x_102 2^-24.18, so the points reach x_102 and stop, 102
// segments deep, within the 104 the fit keeps pending.
static void TestFitAsDeepAsItGoes(void)
{
    s_chain[0] = 1.0;
    for (int k = 1; k < s_chainLength; ++k)
    {
        s_chain[k] = s_chain[k - 1] * (28.0 / 33.0);
    }
    mtwnEasing chain;
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Chain, NULL, &chain) == mtwn_success, "a chain");
    uint32_t count = 0;
    CHECK(mtwnFitLinearEasing(&chain, 0.5, s_points, s_capacity, &count) == mtwn_success &&
              count <= s_capacity,
          "the chain is fitted");
    int deepest = 0;
    for (uint32_t i = 0; i < count && i < s_capacity; ++i)
    {
        for (int k = 1; k < s_chainLength; ++k)
        {
            if (s_points[i].input == s_chain[k] && s_points[i].output == 1.0 && k > deepest)
            {
                deepest = k;
            }
        }
    }
    CHECK(deepest == 102, "split down to the narrowest segment, and no further");
}

// Infinite in the middle, where its miss makes the fit split, and
// infinite at the end: kept points no linear() holds. A NaN at the start
// is the host's broken contract, taken as the progress there.
static double Endless(void* context, double progress)
{
    (void)context;
    return progress > 0.4 && progress < 0.6 ? HUGE_VAL : progress;
}

static double Unbounded(void* context, double progress)
{
    (void)context;
    return progress == 1.0 ? HUGE_VAL : progress;
}

static double Unstarted(void* context, double progress)
{
    (void)context;
    return progress == 0.0 ? -HUGE_VAL : progress;
}

static double Hole(void* context, double progress)
{
    (void)context;
    return progress == 0.0 ? (double)NAN : progress;
}

// A host function's infinity is held at the largest float like any value
// past the floats; its NaN is taken as the progress it was called with.
static void TestTableHostValues(void)
{
    mtwnEasing host;
    float values[3];
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Unbounded, NULL, &host) == mtwn_success &&
              mtwnSampleEasingTable(&host, 3, values) == mtwn_success && values[1] == 0.5f &&
              values[2] == FLT_MAX,
          "a host's infinity held at the largest float");
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Hole, NULL, &host) == mtwn_success &&
              mtwnSampleEasingTable(&host, 3, values) == mtwn_success && values[0] == 0.0f &&
              values[1] == 0.5f && values[2] == 1.0f,
          "a host's NaN taken as the progress");
}

// From 1e308 to -1e308, and infinite everywhere between.
static double Between(void* context, double progress)
{
    (void)context;
    return progress == 0.0 ? 1e308 : (progress == 1.0 ? -1e308 : -HUGE_VAL);
}

// Ends whose difference passes the doubles: the chord between them is
// finite, so a line there is fitted by its two points, and a curve that is
// infinite between them misses it and is refused at the split. The chord
// was infinite too, so the line was split and the curve's miss was NaN,
// taken as none: two points returned for a curve that meets neither.
static void TestFitFarApart(void)
{
    mtwnLinearPoint wide[2] = {{0.0, 0x1.0p1023}, {1.0, -0x1.0p1023}};
    mtwnEasing line;
    uint32_t count = 7;
    CHECK(mtwnMakeLinearPointsEasing(wide, 2, &line) == mtwn_success &&
              mtwnFitLinearEasing(&line, 0x1.0p980, s_points, s_capacity, &count) == mtwn_success &&
              count == 2 && s_points[0].output == 0x1.0p1023 && s_points[1].output == -0x1.0p1023,
          "a line past the doubles from end to end is its two ends");
    mtwnEasing between;
    count = 7;
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Between, NULL, &between) == mtwn_success &&
              mtwnFitLinearEasing(&between, 1e-3, s_points, s_capacity, &count) ==
                  mtwn_errorInvalid &&
              count == 7,
          "a curve infinite between such ends is refused");
}

static void TestFitRefusals(void)
{
    uint32_t count = 7;
    mtwnEasing steps;
    CHECK(mtwnMakeStepsEasing(4, mtwn_jumpEnd, &steps) == mtwn_success, "steps");
    CHECK(mtwnFitLinearEasing(&steps, 1e-3, s_points, s_capacity, &count) == mtwn_errorInvalid,
          "steps are refused");
    mtwnEasing quad;
    CHECK(mtwnMakePowerEasing(mtwn_easeIn, 2.0, &quad) == mtwn_success, "quad");
    CHECK(mtwnFitLinearEasing(&quad, 0.0, s_points, s_capacity, &count) == mtwn_errorInvalid,
          "a zero tolerance");
    CHECK(mtwnFitLinearEasing(&quad, (double)NAN, s_points, s_capacity, &count) ==
              mtwn_errorInvalid,
          "a NaN tolerance");
    CHECK(mtwnFitLinearEasing(&quad, HUGE_VAL, s_points, s_capacity, &count) == mtwn_errorInvalid,
          "an infinite tolerance");
    CHECK(mtwnFitLinearEasing(&quad, 1e-3, NULL, 4, &count) == mtwn_errorInvalid,
          "a capacity without a buffer");
    CHECK(mtwnFitLinearEasing(NULL, 1e-3, s_points, s_capacity, &count) == mtwn_errorInvalid,
          "no easing");
    mtwnEasing forged = quad;
    forged.count = 3;
    CHECK(mtwnFitLinearEasing(&forged, 1e-3, s_points, s_capacity, &count) == mtwn_errorInvalid &&
              count == 7,
          "an easing no maker produced");
    CHECK(mtwnFitLinearEasing(&quad, 1e-3, s_points, s_capacity, NULL) == mtwn_errorInvalid,
          "no count");
    mtwnEasing endless;
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Endless, NULL, &endless) == mtwn_success, "endless");
    CHECK(mtwnFitLinearEasing(&endless, 1e-3, s_points, s_capacity, &count) == mtwn_errorInvalid,
          "a curve infinite at a kept point");
    mtwnEasing unbounded;
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Unbounded, NULL, &unbounded) == mtwn_success,
          "unbounded");
    CHECK(mtwnFitLinearEasing(&unbounded, 1e-3, s_points, s_capacity, &count) == mtwn_errorInvalid,
          "a curve infinite at its end");
    mtwnEasing unstarted;
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Unstarted, NULL, &unstarted) == mtwn_success,
          "unstarted");
    CHECK(mtwnFitLinearEasing(&unstarted, 1e-3, s_points, s_capacity, &count) == mtwn_errorInvalid,
          "a curve infinite at its start");
    CHECK(count == 7, "refusals leave the count as it was");
    mtwnEasing hole;
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Hole, NULL, &hole) == mtwn_success &&
              mtwnFitLinearEasing(&hole, 1e-3, s_points, s_capacity, &count) == mtwn_success &&
              count == 2 && s_points[0].output == 0.0 && s_points[1].output == 1.0,
          "a curve NaN at its start fitted with the progress there");
}

int main(void)
{
    TestEvenTables();
    TestFitsWithinTolerance();
    TestFitLastProbe();
    TestFitCounts();
    TestFitRefusedLate();
    TestToleranceMetExactly();
    TestJumpsEnd();
    TestFitAsDeepAsItGoes();
    TestFitRefusals();
    TestFitFarApart();
    TestTableHostValues();
    return s_failures == 0 ? 0 : 1;
}
