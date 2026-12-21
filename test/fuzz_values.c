// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// The values layer driven by bytes: easings of every
// kind, springs, spring easings, decay, the rubber band, colors,
// rotations, paths, tracks, punch, shake and staggers, made from
// parameters ordinary or wild (zero, negative, tiny, huge, infinite,
// NaN). What is made, sampled at finite inputs, is never NaN, and never
// infinite when every parameter was ordinary; an easing, made from any
// parameters, is finite at every finite progress, and with a field a host
// wrote is refused or still finite; easings meet their ends
// where the API says they do, rotations stay unit, a punch rests outside
// its span, and a stagger that succeeds writes finite offsets. Each also
// meets an oracle that can fail: an easing called monotonic never
// decreases, in the mode drawn; the cubic bezier sampler gives
// mtwnSampleEasing's bits; a color far past its ends from black holds each
// channel at the largest float of its sign, and converts there and back;
// integers stay between their ends; a timing keeps Web Animations'
// ranges; a rough easing's points run in order from (0, 0) to (1, 1); and
// every refusal leaves its output as it was. A crossing count, of a
// level's marks or a node's iteration starts from any iteration start,
// is the exact one or differs within its ends' rounding windows, is
// never negative, and is the sum of its halves'
// (test/test_crossing_exact.h).
//
// Built with MAUL_TWEEN_FUZZ (Clang) it is a libFuzzer target over a
// corpus directory; in the test suite it replays its seeds and a fixed
// set of random inputs. With MTWN_FUZZ_FIT it is fuzz_fit instead: the
// easings alone, each fitted to CSS linear() at a drawn tolerance, which
// the other target leaves out as it costs a thousand times the rest.

#include "test_crossing_exact.h"

#include "maul-tween/easing.h"
#include "maul-tween/interpolate.h"
#include "maul-tween/path.h"
#include "maul-tween/sample.h"
#include "maul-tween/spring.h"
#include "maul-tween/timing.h"

#include <float.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct Bytes
{
    const uint8_t* data;
    size_t size;
    size_t at;
    // Whether every parameter drawn since the last reset was ordinary, and
    // whether every one was finite.
    bool ordinary;
    bool finite;
} Bytes;

static uint32_t Byte(Bytes* in)
{
    return in->at < in->size ? in->data[in->at++] : 0u;
}

static uint32_t Below(Bytes* in, uint32_t n)
{
    return Byte(in) % n;
}

// An ordinary parameter, in (-scale, scale) on a grid of 1/256 of it, or a
// wild one.
static double Param(Bytes* in, double scale)
{
    uint32_t b = Byte(in);
    if (b % 16 < 12)
    {
        uint32_t high = Byte(in);
        uint32_t low = Byte(in);
        double unit = ((double)(high << 8 | low) - 32768.0) / 32768.0;
        return unit * scale;
    }
    in->ordinary = false;
    switch (b % 16)
    {
    case 12:
        return 1e300;
    case 13:
        in->finite = false;
        return (b & 16) != 0 ? HUGE_VAL : -HUGE_VAL;
    case 14:
        in->finite = false;
        return (double)NAN;
    default:
        return (b & 16) != 0 ? 1e-300 : -1e-300;
    }
}

// A positive ordinary parameter, or a wild one.
static double Positive(Bytes* in, double scale)
{
    double p = Param(in, scale);
    return in->ordinary && p == p ? fabs(p) : p;
}

// Parameters drawn in order (a call's arguments and an initializer's
// expressions are evaluated in no set order): positive or not, each to
// its scale.
static void Draw(Bytes* in, double* out, int count, const double* scales, bool positive)
{
    for (int i = 0; i < count; ++i)
    {
        out[i] = positive ? Positive(in, scales[i]) : Param(in, scales[i]);
    }
}

static mtwnVec4 Vec(Bytes* in, double xy, double z, double w)
{
    double p[4];
    Draw(in, p, 4, (const double[]){xy, xy, z, w}, false);
    return (mtwnVec4){(float)p[0], (float)p[1], (float)p[2], (float)p[3]};
}

static bool s_bad;

// A broken promise, as the family's one line a fuzz report keeps: where
// it was checked, the promise and the value that broke it, never the
// input's bytes. The run goes on and traps at its end.
static void FailAt(int line, const char* what, double value)
{
    fprintf(stderr, "test/fuzz_values.c:%d: expectation failed: %s (%.17g)\n", line, what, value);
    s_bad = true;
}

#define Fail(what, value) FailAt(__LINE__, what, value)

// A sampled result: never NaN from finite parameters, and finite from
// ordinary ones.
static void Check(const Bytes* in, const char* what, double value)
{
    if ((in->finite && isnan(value)) || (in->ordinary && isinf(value)))
    {
        Fail(what, value);
    }
}

// Each component checked alone: infinities of opposite signs in two of
// them are no NaN of the function's.
static void CheckEach(const Bytes* in, const char* what, const double* values, int count)
{
    for (int i = 0; i < count; ++i)
    {
        Check(in, what, values[i]);
    }
}

static const double s_progress[] = {-1.5, -0.25,         0.0, 0x1p-40, 0.1, 0.5,
                                    0.75, 1.0 - 0x1p-40, 1.0, 1.25,    2.5};

// And for an easing, progress so far out that a mode's 2p overflows.
static const double s_farProgress[] = {-DBL_MAX, -0x1.8p1023, 0x1.8p1023, DBL_MAX};

// The fit's tolerance (fuzz_fit's alone). A fit costs about as many
// points as the curve needs, so an even draw of the tolerance spent the
// target's time on a few fits near the limit (19 inputs a second): most
// draws are from 2^-2 to 2^-16 now, one in sixteen is one the fit
// refuses, and only an input drawn deep may take one that runs the fit
// to MTWN_MAX_FIT_POINTS, once. An easing of a wild parameter is the
// other way to the limit (Easings).
static double FitTolerance(Bytes* in, bool* deep)
{
    uint32_t b = Byte(in);
    if (b % 16 == 0)
    {
        static const double refused[4] = {0.0, -0x1p-8, (double)NAN, HUGE_VAL};
        return refused[b / 16 % 4];
    }
    if (b % 16 == 1 && *deep)
    {
        *deep = false;
        return (b & 16) != 0 ? 1e-300 : 0x1p-40;
    }
    return ldexp(1.0 + (double)Byte(in) / 256.0, -(int)(2 + b % 15));
}

// An easing a maker made, at a finite progress: taken, and finite.
static double Eased(const mtwnEasing* e, double progress, bool before)
{
    double eased = (double)NAN;
    if (mtwnSampleEasing(e, progress, before, &eased) != mtwn_success || !isfinite(eased))
    {
        Fail("an easing's value", eased);
    }
    return eased;
}

// Any double, from eight bytes.
static double AnyDouble(Bytes* in)
{
    uint64_t bits = 0;
    for (int i = 0; i < 8; ++i)
    {
        bits = bits << 8 | Byte(in);
    }
    double value = 0.0;
    memcpy(&value, &bits, sizeof value);
    return value;
}

// A forged easing at a progress: refused, or finite.
static void ForgedAt(const mtwnEasing* e, double progress)
{
    double eased = 0.0;
    if (mtwnSampleEasing(e, progress, false, &eased) == mtwn_success && !isfinite(eased))
    {
        Fail("a forged easing taken and not finite", eased);
    }
}

// A made easing with one field a host wrote: refused, or finite at every
// progress. Not for linear() or a host function, whose points and
// function the host owns.
static void Forged(Bytes* in, const mtwnEasing* made)
{
    mtwnEasing e = *made;
    uint32_t field = Below(in, 8);
    if (field < 5)
    {
        e.parameters[field] = AnyDouble(in);
    }
    else if (field == 5)
    {
        e.count = 0;
        for (int i = 0; i < 4; ++i)
        {
            e.count = e.count << 8 | Byte(in);
        }
    }
    else if (field == 6)
    {
        e.kind = (mtwnEasingKind)Byte(in);
    }
    else
    {
        e.position = (mtwnStepPosition)Byte(in);
    }
    for (size_t i = 0; i < sizeof s_progress / sizeof s_progress[0]; ++i)
    {
        ForgedAt(&e, s_progress[i]);
    }
    for (size_t i = 0; i < sizeof s_farProgress / sizeof s_farProgress[0]; ++i)
    {
        ForgedAt(&e, s_farProgress[i]);
    }
}

// An easing mtwnIsEasingMonotonic approves never decreases over the
// progresses in order, from far before 0 to far past 1; a cubic bezier
// through mtwnSampleEasing may fall an ulp or so short, as its header says,
// and is let fall 2^-40.
static void Monotone(const mtwnEasing* e)
{
    bool monotonic = false;
    if (mtwnIsEasingMonotonic(e, &monotonic) != mtwn_success)
    {
        Fail("a made easing refused by the monotonic check", (double)e->kind);
        return;
    }
    if (!monotonic)
    {
        return;
    }
    double slack = e->kind == mtwn_easingCubicBezier ? 0x1p-40 : 0.0;
    const double inOrder[] = {-DBL_MAX, -1.5,          -0.25, 0.0,  0x1p-40, 0.1,    0.5,
                              0.75,     1.0 - 0x1p-40, 1.0,   1.25, 2.5,     DBL_MAX};
    double last = -HUGE_VAL;
    for (size_t i = 0; i < sizeof inOrder / sizeof inOrder[0]; ++i)
    {
        double eased = Eased(e, inOrder[i], false);
        if (eased < last - slack)
        {
            Fail("a monotonic easing decreases", inOrder[i]);
        }
        last = eased > last ? eased : last;
    }
}

// mtwnSampleCubicBezierEasing gives mtwnSampleEasing's bits for a cubic
// bezier or the linear easing, and refuses every other kind.
static void BezierAlone(const mtwnEasing* e)
{
    bool takes = e->kind == mtwn_easingCubicBezier || e->kind == mtwn_easingLinear;
    const double at[] = {-DBL_MAX, -1.5, 0.0, 0.1, 0.5, 1.0, 2.5, DBL_MAX};
    for (size_t i = 0; i < sizeof at / sizeof at[0]; ++i)
    {
        double alone = (double)NAN;
        mtwnResult r = mtwnSampleCubicBezierEasing(e, at[i], &alone);
        if ((r == mtwn_success) != takes ||
            (takes && memcmp(&alone, &(double){Eased(e, at[i], false)}, sizeof alone) != 0))
        {
            Fail("the cubic bezier sampler", at[i]);
        }
    }
}

// The fit of linear() is fuzz_fit's: at its limit it takes a thousand
// times another section's inputs, so here it would starve the rest.
static void Easings(Bytes* in, bool fit, bool* deep)
{
    in->ordinary = true;
    in->finite = true;
    mtwnEasing e;
    // A linear() easing references its points: they outlive it here.
    mtwnLinearPoint points[8];
    mtwnResult r = mtwn_errorInvalid;
    mtwnEaseMode mode = (mtwnEaseMode)Below(in, 5);
    uint32_t kind = Below(in, 9);
    bool ends = true;
    switch (kind)
    {
    case 0:
        r = mtwnMakePowerEasing(mode, Param(in, 8.0), &e);
        break;
    case 1:
        r = mtwnMakePennerEasing((mtwnEasingKind)Below(in, 14), mode, &e);
        break;
    case 2:
        r = mtwnMakeBackEasing(mode, Param(in, 10.0), &e);
        break;
    case 3:
    {
        double p[2];
        Draw(in, p, 2, (const double[]){4.0, 2.0}, false);
        r = mtwnMakeElasticEasing(mode, p[0], p[1], &e);
    }
    break;
    case 4:
    {
        double p[4];
        Draw(in, p, 4, (const double[]){1.5, 4.0, 1.5, 4.0}, false);
        r = mtwnMakeCubicBezierEasing(p[0], p[1], p[2], p[3], &e);
    }
    break;
    case 5:
    {
        uint32_t steps = Below(in, 12);
        r = mtwnMakeStepsEasing(steps, (mtwnStepPosition)Below(in, 5), &e);
    }
        ends = false;
        break;
    case 6:
        r = mtwnMakeCssEasing((mtwnCssKeyword)Below(in, 8), &e);
        ends = false;
        break;
    case 7:
    {
        uint32_t count = Below(in, 9);
        for (uint32_t i = 0; i < count; ++i)
        {
            points[i].input = Below(in, 4) == 0 ? (double)NAN : Param(in, 1.5);
            points[i].output = Param(in, 2.0);
        }
        r = mtwnMakeLinearPointsEasing(points, count, &e);
        ends = false;
        break;
    }
    default:
    {
        mtwnSpring spring;
        double p[4];
        Draw(in, p, 1, (const double[]){2.0}, true);
        Draw(in, p + 1, 1, (const double[]){1.0}, false);
        Draw(in, p + 2, 1, (const double[]){3.0}, true);
        Draw(in, p + 3, 1, (const double[]){20.0}, false);
        if (mtwnMakeSpringFromDuration(p[0], p[1], &spring) != mtwn_success)
        {
            return;
        }
        r = mtwnMakeSpringEasing(&spring, p[2], p[3], mode, &e);
        break;
    }
    }
    if (r != mtwn_success)
    {
        return;
    }
    // CSS's curves take the mode drawn too, through mtwnSetEaseMode; an
    // unknown one is refused, leaving the easing as it was.
    if (kind >= 4 && kind <= 7)
    {
        mtwnEasing was = e;
        mtwnResult set = mtwnSetEaseMode(&e, mode);
        if ((set == mtwn_success) != ((uint32_t)mode <= mtwn_easeOutIn) ||
            (set != mtwn_success && memcmp(&e, &was, sizeof e) != 0) ||
            (set == mtwn_success && e.mode != mode))
        {
            Fail("an easing's mode", (double)mode);
        }
    }
    for (size_t i = 0; i < sizeof s_progress / sizeof s_progress[0]; ++i)
    {
        (void)Eased(&e, s_progress[i], false);
        (void)Eased(&e, s_progress[i], true);
    }
    for (size_t i = 0; i < sizeof s_farProgress / sizeof s_farProgress[0]; ++i)
    {
        (void)Eased(&e, s_farProgress[i], false);
        (void)Eased(&e, s_farProgress[i], true);
    }
    if (ends && in->ordinary && (Eased(&e, 0.0, false) != 0.0 || Eased(&e, 1.0, false) != 1.0))
    {
        Fail("an easing's ends", Eased(&e, 1.0, false));
    }
    Monotone(&e);
    BezierAlone(&e);
    if (e.kind != mtwn_easingLinearPoints)
    {
        Forged(in, &e);
    }
    float samples[16];
    if (mtwnSampleEasingTable(&e, 16, samples) == mtwn_success)
    {
        for (int i = 0; i < 16; ++i)
        {
            Check(in, "a sampled easing", (double)samples[i]);
        }
    }
    if (!fit)
    {
        return;
    }
    // A wild parameter the makers take, a back's overshoot or a Bezier's
    // y or a linear() output of 1e300, runs the fit to its limit at any
    // tolerance: such an easing is fitted only on the deep draw, once.
    if (!in->ordinary)
    {
        if (!*deep)
        {
            return;
        }
        *deep = false;
    }
    static mtwnLinearPoint fitted[256];
    uint32_t fittedCount = 0;
    if (mtwnFitLinearEasing(&e, FitTolerance(in, deep), fitted, 256, &fittedCount) == mtwn_success)
    {
        mtwnEasing linear;
        if (mtwnMakeLinearPointsEasing(fitted, fittedCount, &linear) != mtwn_success)
        {
            Fail("a fitted linear() refused", (double)fittedCount);
            return;
        }
        (void)Eased(&linear, 0.5, false);
    }
}

static void Springs(Bytes* in)
{
    in->ordinary = true;
    in->finite = true;
    mtwnSpring spring;
    mtwnResult r = mtwn_errorInvalid;
    switch (Below(in, 3))
    {
    case 0:
    {
        double p[3];
        Draw(in, p, 3, (const double[]){1000.0, 60.0, 4.0}, true);
        r = mtwnMakeSpring(p[0], p[1], p[2], &spring);
    }
    break;
    case 1:
    {
        double p[2];
        Draw(in, p, 2, (const double[]){20.0, 2.0}, true);
        r = mtwnMakeSpringFromFrequency(p[0], p[1], &spring);
    }
    break;
    default:
    {
        double p[2];
        Draw(in, p, 1, (const double[]){3.0}, true);
        Draw(in, p + 1, 1, (const double[]){1.0}, false);
        r = mtwnMakeSpringFromDuration(p[0], p[1], &spring);
    }
    break;
    }
    if (r != mtwn_success)
    {
        return;
    }
    double offset = Param(in, 100.0);
    double velocity = Param(in, 1000.0);
    double seconds[] = {0.0, 0.016, 0.5, 3.0, 60.0};
    // A start not finite is refused, its outputs left as they were.
    bool start = isfinite(offset) && isfinite(velocity);
    for (int i = 0; i < 5; ++i)
    {
        mtwnSpringMotion m = {0.0, 0.0, 0.0, 0.0};
        if (mtwnComputeSpringMotion(&spring, seconds[i], &m) != mtwn_success)
        {
            Fail("a made spring's motion refused", seconds[i]);
        }
        CheckEach(in, "a spring's motion",
                  (const double[]){m.offsetFromOffset, m.offsetFromVelocity, m.velocityFromOffset,
                                   m.velocityFromVelocity},
                  4);
        double o = 0.0;
        double v = 0.0;
        bool sampled =
            mtwnSampleSpring(&spring, offset, velocity, seconds[i], &o, &v) == mtwn_success;
        if (sampled != start || (!sampled && (o != 0.0 || v != 0.0)))
        {
            Fail("a spring's sample refused or taken", offset);
        }
        Check(in, "a spring's offset", o);
        Check(in, "a spring's velocity", v);
    }
    double tolerances[2];
    Draw(in, tolerances, 2, (const double[]){1.0, 1.0}, true);
    double settle = 0.0;
    bool settled = mtwnComputeSpringSettlingTime(&spring, offset, velocity, tolerances[0],
                                                 tolerances[1], &settle) == mtwn_success;
    if (settled != (start && tolerances[0] > 0.0 && tolerances[1] > 0.0) || isnan(settle) ||
        settle < 0.0)
    {
        Fail("a spring's settling time", settle);
    }
}

// A decay from a share kept each millisecond: taken exactly for a share
// above 0 and below 1, at -1000 ln of it to the logarithm's rounding,
// refused otherwise with the output left.
static void Decelerations(double share)
{
    mtwnDecay decay = {-1.0};
    mtwnResult made = mtwnMakeDecayFromDeceleration(share, &decay);
    if ((made == mtwn_success) != (share > 0.0 && share < 1.0) ||
        (made != mtwn_success && decay.rate != -1.0) ||
        (made == mtwn_success &&
         !(fabs(decay.rate + 1000.0 * log(share)) <= 1e-13 * fabs(1000.0 * log(share)))))
    {
        Fail("a decay from a deceleration", share);
    }
}

static void Decays(Bytes* in)
{
    in->ordinary = true;
    in->finite = true;
    mtwnDecay decay;
    double rate = Positive(in, 20.0);
    Decelerations(rate / 20.0);
    if (mtwnMakeDecay(rate, &decay) != mtwn_success)
    {
        return;
    }
    double position = Param(in, 1000.0);
    double velocity = Param(in, 5000.0);
    double seconds[] = {0.0, 0.016, 1.0, 100.0};
    bool startFinite = isfinite(position) && isfinite(velocity);
    for (int i = 0; i < 4; ++i)
    {
        double p = 0.0;
        double v = 0.0;
        bool sampled =
            mtwnSampleDecay(&decay, position, velocity, seconds[i], &p, &v) == mtwn_success;
        if (sampled != startFinite || (!sampled && (p != 0.0 || v != 0.0)))
        {
            Fail("a decay's sample refused or taken", position);
        }
        Check(in, "a decay's position", p);
        Check(in, "a decay's velocity", v);
    }
    double stopSpeed = Param(in, 10.0);
    double target = Param(in, 1000.0);
    double stop = 0.0;
    double cross = 0.0;
    bool stopped = mtwnComputeDecayStopTime(&decay, velocity, stopSpeed, &stop) == mtwn_success;
    bool crossed =
        mtwnComputeDecayCrossingTime(&decay, position, velocity, target, &cross) == mtwn_success;
    if (stopped != (isfinite(velocity) && stopSpeed > 0.0) ||
        crossed != (startFinite && isfinite(target)) || isnan(stop) || isnan(cross) || stop < 0.0 ||
        cross < 0.0)
    {
        Fail("a decay's time", isnan(stop) || stop < 0.0 ? stop : cross);
    }
    in->ordinary = true;
    in->finite = true;
    double distance = Param(in, 1e4);
    double dimension = Param(in, 2000.0);
    double coefficient = Param(in, 1.0);
    // Refused exactly where its arguments are outside what it takes.
    bool bands = dimension > 0.0 && coefficient > 0.0 && !isnan(distance);
    double band = 0.0;
    if ((mtwnApplyRubberBand(distance, dimension, coefficient, &band) == mtwn_success) != bands)
    {
        Fail("the rubber band's refusal", distance);
    }
    if (bands && (isnan(band) || (in->ordinary && isinf(band)) ||
                  (band != 0.0 && (band > 0.0) != (distance > 0.0))))
    {
        Fail("the rubber band", band);
    }
    double back = 0.0;
    if (bands &&
        (mtwnInvertRubberBand(band, dimension, coefficient, &back) != mtwn_success || isnan(back)))
    {
        Fail("the rubber band's inverse", back);
    }
    // Inertia: a landing's rate, and a bounded decay
    // with its bounce.
    in->ordinary = true;
    in->finite = true;
    double start[3];
    Draw(in, start, 3, (const double[]){1000.0, 5000.0, 1000.0}, false);
    mtwnDecay landing;
    if (mtwnMakeDecayToRest(start[0], start[1], start[2], &landing) == mtwn_success &&
        !(landing.rate > 0.0 && isfinite(landing.rate)))
    {
        Fail("a landing's rate", landing.rate);
    }
    double bounds[4];
    Draw(in, bounds, 4, (const double[]){1000.0, 1000.0, 1000.0, 50.0}, false);
    mtwnSpring bounce;
    mtwnBoundedDecay bounded;
    if (mtwnMakeSpring(fabs(bounds[2]), fabs(bounds[3]), 1.0, &bounce) != mtwn_success ||
        mtwnMakeBoundedDecay(&decay, &bounce, fmin(bounds[0], bounds[1]),
                             fmax(bounds[0], bounds[1]), &bounded) != mtwn_success)
    {
        return;
    }
    bool finite = isfinite(start[0]) && isfinite(start[1]);
    for (int i = 0; i < 4; ++i)
    {
        double p = 0.0;
        double v = 0.0;
        bool sampled = mtwnSampleBoundedDecay(&bounded, start[0], start[1], seconds[i], &p, &v) ==
                       mtwn_success;
        if (sampled != finite || (!sampled && (p != 0.0 || v != 0.0)))
        {
            Fail("a bounded decay's sample refused or taken", start[0]);
        }
        Check(in, "a bounded decay's position", p);
        Check(in, "a bounded decay's velocity", v);
    }
    double still = 0.0;
    bool stilled = mtwnComputeBoundedDecayStopTime(&bounded, start[0], start[1], 0.5, 1.0,
                                                   &still) == mtwn_success;
    if (stilled != finite || isnan(still) || still < 0.0)
    {
        Fail("a bounded decay's stop", still);
    }
}

// A made punch or shake with one field a host wrote, from a generator
// seeded by the input so far, so it consumes no more: each call refuses
// it, or gives a factor from -1 to 1; never an undefined cast (UBSan),
// whatever the frequency times the time.
static void ForgedSignals(const Bytes* in, const mtwnPunch* punch, const mtwnShake* shake)
{
    static const double s_wild[] = {0.0,       -0.0,   -1.0,   (double)NAN, (double)INFINITY,
                                    0x1p-1074, 0x1p53, 0x1p64, 0x1p100,     DBL_MAX,
                                    1e-300,    0.5};
    uint64_t state = 0x2545F4914F6CDD1Du;
    for (size_t i = 0; i < in->at; ++i)
    {
        state = (state ^ in->data[i]) * 0x100000001B3u;
    }
    static const double s_times[] = {-1.0, 0.0, 1e-3, 0.5, 2.0, 1e30};
    for (int round = 0; round < 3; ++round)
    {
        state = state * 6364136223846793005u + 1442695040888963407u;
        uint32_t field = (uint32_t)((state >> 33) % 3);
        double wild = s_wild[(state >> 40) % (sizeof s_wild / sizeof s_wild[0])];
        mtwnPunch p = punch != NULL ? *punch : (mtwnPunch){1.0, 1.0, 1.0};
        mtwnShake k = shake != NULL ? *shake : (mtwnShake){1.0, 1.0, 1.0, 0};
        *(field == 0 ? &p.frequency : field == 1 ? &p.duration : &p.exponent) = wild;
        *(field == 0 ? &k.frequency : field == 1 ? &k.duration : &k.exponent) = wild;
        for (size_t t = 0; t < sizeof s_times / sizeof s_times[0]; ++t)
        {
            double f = 0.0;
            if (punch != NULL && mtwnSamplePunch(&p, s_times[t] * p.duration, &f) == mtwn_success &&
                !(fabs(f) <= 1.0))
            {
                Fail("a forged punch taken and out of range", f);
            }
            double seconds = s_times[t] * k.duration;
            if (shake != NULL &&
                ((mtwnSampleShake(&k, 1, seconds, &f) == mtwn_success && !(fabs(f) <= 1.0)) ||
                 (mtwnSampleShakeNoise(&k, 1, seconds, &f) == mtwn_success && !(fabs(f) <= 1.0))))
            {
                Fail("a forged shake taken and out of range", f);
            }
        }
    }
}

// The next of a generator's doubles: a sign, 53 bits and a power of two
// within 2^20 of 1 or anywhere from 2^-1074 to 2^1023.
static double Drawn(uint64_t* state)
{
    *state = *state * 6364136223846793005u + 1442695040888963407u;
    uint64_t bits = *state;
    *state = *state * 6364136223846793005u + 1442695040888963407u;
    uint64_t spread = *state >> 32;
    int exponent = spread % 2 == 0 ? (int)(spread % 41) - 20 : (int)(spread % 2098) - 1074;
    double value = ldexp((double)(bits >> 11) * 0x1p-53, exponent);
    return (bits & 1u) != 0 ? -value : value;
}

// A generator's state seeded by the input so far, so that what it draws
// takes no bytes and the seeds keep their paths.
static uint64_t Seeded(const Bytes* in, uint64_t seed)
{
    for (size_t i = 0; i < in->at; ++i)
    {
        seed = (seed ^ in->data[i]) * 0x100000001B3u;
    }
    return seed;
}

static uint64_t Next(uint64_t* state)
{
    *state = *state * 6364136223846793005u + 1442695040888963407u;
    return *state >> 16;
}

// The values a forged mix's field takes: refusals' edges, a mix's own
// bounds (pi, two turns, 700, a squared length an ulp past 1) and wild
// ones.
static const double s_wildMix[] = {0.0,
                                   -0.0,
                                   -1.0,
                                   (double)NAN,
                                   (double)INFINITY,
                                   -(double)INFINITY,
                                   0x1p-1074,
                                   1e-300,
                                   0.5,
                                   1.0,
                                   1.0 + 0x1p-50,
                                   3.141592653589793,
                                   3.1415926535897936,
                                   12.566370614359172,
                                   700.0,
                                   -700.0,
                                   0x1p53,
                                   0x1p100,
                                   1e300,
                                   DBL_MAX,
                                   -DBL_MAX};

// One of a mix's fields written by a host: a double among its first ones,
// a float among those after them, or a byte after those.
static void Overwrite(void* mix, size_t doubles, size_t floats, size_t bytes, uint64_t* state)
{
    unsigned char* at = (unsigned char*)mix;
    double wild = s_wildMix[Next(state) % (sizeof s_wildMix / sizeof s_wildMix[0])];
    size_t field = (size_t)(Next(state) % (doubles + floats + bytes));
    if (field < doubles)
    {
        memcpy(at + field * sizeof(double), &wild, sizeof wild);
    }
    else if (field < doubles + floats)
    {
        float narrow = (float)fmax(fmin(wild, (double)FLT_MAX), -(double)FLT_MAX);
        narrow = isnan(wild) ? (float)NAN : narrow;
        memcpy(at + doubles * sizeof(double) + (field - doubles) * sizeof(float), &narrow,
               sizeof narrow);
    }
    else
    {
        at[doubles * sizeof(double) + floats * sizeof(float) + (field - doubles - floats)] =
            (unsigned char)Next(state);
    }
}

// The progresses a forged mix is sampled at.
static double ForgedProgress(int i, uint64_t* state)
{
    if (i < 4)
    {
        return s_farProgress[i];
    }
    if (i < 4 + (int)(sizeof s_progress / sizeof s_progress[0]))
    {
        return s_progress[i - 4];
    }
    return Drawn(state);
}

static bool Finite4(double a, double b, double c, double d)
{
    return isfinite(a) && isfinite(b) && isfinite(c) && isfinite(d);
}

// A made color or rotation mix with fields a host wrote, three rounds of
// one each: refused, or as the check promises, finite.
static void ForgedTurns(const Bytes* in, const mtwnColorMix* colors,
                        const mtwnRotationMix* rotations)
{
    uint64_t state = Seeded(in, 0x6A09E667F3BCC909u);
    int count = 4 + (int)(sizeof s_progress / sizeof s_progress[0]) + 4;
    for (int round = 0; round < 3; ++round)
    {
        mtwnColorMix c = colors != NULL ? *colors : (mtwnColorMix){0};
        mtwnRotationMix r = rotations != NULL ? *rotations : (mtwnRotationMix){0};
        Overwrite(&c, 8, 8, 8, &state);
        Overwrite(&r, 9, 8, 0, &state);
        for (int i = 0; i < count; ++i)
        {
            double progress = ForgedProgress(i, &state);
            mtwnColor color = {0};
            if (colors != NULL && mtwnMixColor(&c, progress, &color) == mtwn_success &&
                !Finite4((double)color.red, (double)color.green, (double)color.blue,
                         (double)color.alpha))
            {
                Fail("a forged color mix taken and not finite", progress);
            }
            mtwnQuat q = {0};
            if (rotations != NULL && mtwnMixRotation(&r, progress, &q) == mtwn_success &&
                !Finite4((double)q.x, (double)q.y, (double)q.z, (double)q.w))
            {
                Fail("a forged rotation mix taken and not finite", progress);
            }
        }
    }
}

// Scales and zooms a maker gives, from a generator seeded by the input so
// far: no NaN at any progress, out to the largest double either way; then
// each with fields a host wrote, refused or with no NaN either.
static void Zooms(const Bytes* in)
{
    uint64_t state = Seeded(in, 0x9E3779B97F4A7C15u);
    int count = 4 + (int)(sizeof s_progress / sizeof s_progress[0]) + 4;
    for (int round = 0; round < 4; ++round)
    {
        mtwnZoomView from = {Drawn(&state), Drawn(&state), fabs(Drawn(&state))};
        mtwnZoomView to = {Drawn(&state), Drawn(&state), fabs(Drawn(&state))};
        double rho = fabs(Drawn(&state));
        // A pan along one axis, or none.
        to.y = round == 1 ? from.y : to.y;
        to.x = round == 2 ? from.x : to.x;
        mtwnScaleMix scale;
        if (mtwnMakeScaleMix(from.width, to.width, &scale) == mtwn_success)
        {
            for (int forged = 0; forged < 4; ++forged)
            {
                mtwnScaleMix s = scale;
                if (forged > 0)
                {
                    Overwrite(&s, 4, 0, 0, &state);
                }
                for (int i = 0; i < count; ++i)
                {
                    double progress = ForgedProgress(i, &state);
                    double v = 0.0;
                    mtwnResult r = mtwnMixScale(&s, progress, &v);
                    if ((forged == 0 && r != mtwn_success) || (r == mtwn_success && isnan(v)))
                    {
                        Fail("a scale refused or NaN", progress);
                    }
                }
            }
        }
        mtwnZoomMix zoom;
        if (mtwnMakeZoomMix(from, to, rho, &zoom) != mtwn_success)
        {
            continue;
        }
        for (int forged = 0; forged < 4; ++forged)
        {
            mtwnZoomMix z = zoom;
            if (forged > 0)
            {
                Overwrite(&z, 15, 0, 0, &state);
            }
            double length = 0.0;
            mtwnResult measured = mtwnComputeZoomLength(&z, &length);
            if ((forged == 0 && measured != mtwn_success) ||
                (measured == mtwn_success && isnan(length)))
            {
                Fail("a zoom's length refused or NaN", length);
            }
            for (int i = 0; i < count; ++i)
            {
                double progress = ForgedProgress(i, &state);
                mtwnZoomView v = {0};
                mtwnResult r = mtwnMixZoom(&z, progress, &v);
                if ((forged == 0 && r != mtwn_success) ||
                    (r == mtwn_success && (isnan(v.x) || isnan(v.y) || isnan(v.width))))
                {
                    Fail("a zoom's view refused or NaN", progress);
                }
            }
        }
    }
}

// An integer mix of the angles drawn, scaled to integers up to 2^52, where
// it is exact between its ends: the ends exactly at 0 and 1, between them
// within the ends, and never back over progress in order; a progress not
// finite refused, leaving the output. A discrete mix gives from below 1/2
// and to from it.
static void Integers(const double angles[3])
{
    if (!(fabs(angles[0]) < 1024.0) || !(fabs(angles[1]) < 1024.0))
    {
        return;
    }
    const int64_t from = (int64_t)(angles[0] * 0x1p42);
    const int64_t to = (int64_t)(angles[1] * 0x1p42);
    int64_t kept = 7;
    mtwnResult mixed = mtwnMixInteger(from, to, angles[2], &kept);
    if ((mixed == mtwn_success) != (bool)isfinite(angles[2]) ||
        (mixed != mtwn_success && kept != 7))
    {
        Fail("an integer's refusal", angles[2]);
    }
    const int64_t low = from < to ? from : to;
    const int64_t high = from < to ? to : from;
    const double inOrder[] = {0.0, 0x1p-40, 0.1, 0.5, 0.75, 1.0 - 0x1p-40, 1.0};
    int64_t last = from;
    for (size_t i = 0; i < sizeof inOrder / sizeof inOrder[0]; ++i)
    {
        int64_t value = 0;
        if (mtwnMixInteger(from, to, inOrder[i], &value) != mtwn_success || value < low ||
            value > high || (from <= to ? value < last : value > last) ||
            (inOrder[i] == 0.0 && value != from) || (inOrder[i] == 1.0 && value != to))
        {
            Fail("an integer between its ends", inOrder[i]);
        }
        last = value;
        uint32_t discrete = 0;
        if (mtwnMixDiscrete(3u, 9u, inOrder[i], &discrete) != mtwn_success ||
            discrete != (inOrder[i] < 0.5 ? 3u : 9u))
        {
            Fail("a discrete value", inOrder[i]);
        }
    }
}

// Past the floats from black, in each space: 1e110 and 1e200 pass the
// cube of an Oklab coordinate near 1, 1.5 2^1023 and the largest double
// the mix's step too.
static const double s_pastFloats[] = {-DBL_MAX, -0x1.8p1023, -1e200,     -1e110,
                                      1e110,    1e200,       0x1.8p1023, DBL_MAX};

// From black, whose OkLCh hue is powerless and takes the other end's, a
// color c at progress p is p times c's coordinates in every space, so its
// linear sRGB is p times c's, or p^3 in Oklab and OkLCh. Far out, each
// channel of c not near 0 (beside the largest, where a conversion's
// rounding could give the other sign) is held at the largest float of
// sign(p) times its own, alpha 1.
static void FarColors(mtwnColor c)
{
    c.alpha = 1.0f;
    const float channels[3] = {c.red, c.green, c.blue};
    float largest = fmaxf(fabsf(c.red), fmaxf(fabsf(c.green), fabsf(c.blue)));
    if (!(largest > 0.0f) || !isfinite(largest))
    {
        return;
    }
    double lch[4];
    if (mtwnConvertColorToSpace(c, mtwn_colorOklch, lch) != mtwn_success)
    {
        Fail("a color's OkLCh refused", (double)c.red);
        return;
    }
    for (int space = 0; space < 4; ++space)
    {
        // A powerless hue, a near gray's, counts as 0 from black too: the
        // line then holds none of c's own.
        if (space == mtwn_colorOklch && isnan(lch[2]))
        {
            continue;
        }
        mtwnColorMix mix;
        if (mtwnMakeColorMix((mtwnColor){0.0f, 0.0f, 0.0f, 1.0f}, c, (mtwnColorSpace)space,
                             mtwn_hueShorter, &mix) != mtwn_success)
        {
            Fail("a color from black refused", (double)space);
            return;
        }
        for (size_t i = 0; i < sizeof s_pastFloats / sizeof s_pastFloats[0]; ++i)
        {
            double p = s_pastFloats[i];
            mtwnColor out = {0};
            if (mtwnMixColor(&mix, p, &out) != mtwn_success || out.alpha != 1.0f)
            {
                Fail("a color past the floats refused", p);
                continue;
            }
            const float got[3] = {out.red, out.green, out.blue};
            for (int k = 0; k < 3; ++k)
            {
                float want = (p > 0.0) == (channels[k] > 0.0f) ? 0x1.fffffep127f : -0x1.fffffep127f;
                if (fabsf(channels[k]) >= 1e-3f * largest && got[k] != want)
                {
                    Fail("a color past the floats has a channel's sign wrong", p);
                }
            }
        }
    }
}

// A color converted to each space and back is itself, within its floats'
// rounding beside the largest channel; its coordinates times 1e110 or
// 1e200, the hue apart, convert back to each channel of the color not near
// 0 held at the largest float of its sign, as linear sRGB is the
// coordinates' factor, or its cube, times the color's.
static void Conversions(mtwnColor c)
{
    float largest = fmaxf(fabsf(c.red), fmaxf(fabsf(c.green), fabsf(c.blue)));
    if (!isfinite(largest) || !(c.alpha >= 0.0f && c.alpha <= 1.0f))
    {
        return;
    }
    const float channels[3] = {c.red, c.green, c.blue};
    for (int space = 0; space < 4; ++space)
    {
        double coordinates[4];
        mtwnColor back = {0};
        if (mtwnConvertColorToSpace(c, (mtwnColorSpace)space, coordinates) != mtwn_success ||
            mtwnConvertColorFromSpace(coordinates, (mtwnColorSpace)space, &back) != mtwn_success)
        {
            Fail("a color's conversion refused", (double)space);
            continue;
        }
        // A powerless hue converts back as 0: a near gray keeps none of its
        // own.
        if (space == mtwn_colorOklch && isnan(coordinates[2]))
        {
            continue;
        }
        const float got[3] = {back.red, back.green, back.blue};
        for (int k = 0; k < 3; ++k)
        {
            double bound = 0x1p-22 * fabs((double)channels[k]) + 1e-9 * (double)largest + 1e-37;
            if (!(fabs((double)got[k] - (double)channels[k]) <= bound))
            {
                Fail("a color converted there and back", (double)got[k]);
            }
        }
        if (back.alpha != c.alpha || !(largest > 0.0f))
        {
            if (back.alpha != c.alpha)
            {
                Fail("a color's alpha converted there and back", (double)back.alpha);
            }
            continue;
        }
        const double factors[2] = {1e110, 1e200};
        for (int f = 0; f < 2; ++f)
        {
            double scaled[4] = {coordinates[0] * factors[f], coordinates[1] * factors[f],
                                coordinates[2] * factors[f], coordinates[3]};
            if (space == mtwn_colorOklch)
            {
                scaled[2] = coordinates[2];
            }
            mtwnColor far = {0};
            if (mtwnConvertColorFromSpace(scaled, (mtwnColorSpace)space, &far) != mtwn_success)
            {
                Fail("a color's far coordinates refused", factors[f]);
                continue;
            }
            const float farGot[3] = {far.red, far.green, far.blue};
            for (int k = 0; k < 3; ++k)
            {
                float want = channels[k] > 0.0f ? 0x1.fffffep127f : -0x1.fffffep127f;
                if (fabsf(channels[k]) >= 1e-3f * largest && farGot[k] != want)
                {
                    Fail("a color's far coordinates have a channel's sign wrong", factors[f]);
                }
            }
        }
    }
}

static void Values(Bytes* in)
{
    in->ordinary = true;
    in->finite = true;
    mtwnVec4 a = Vec(in, 1.5, 1.5, 1.2);
    mtwnVec4 b = Vec(in, 1.5, 1.5, 1.2);
    mtwnColor from = {a.x, a.y, a.z, a.w};
    mtwnColor to = {b.x, b.y, b.z, b.w};
    mtwnColorSpace space = (mtwnColorSpace)Below(in, 5);
    mtwnColorMix colors;
    bool coloured =
        mtwnMakeColorMix(from, to, space, (mtwnHueMethod)Below(in, 5), &colors) == mtwn_success;
    if (coloured)
    {
        for (size_t i = 0; i < sizeof s_progress / sizeof s_progress[0]; ++i)
        {
            mtwnColor c = {0};
            if (mtwnMixColor(&colors, s_progress[i], &c) != mtwn_success)
            {
                Fail("a color mix refused", s_progress[i]);
            }
            CheckEach(
                in, "a color",
                (const double[]){(double)c.red, (double)c.green, (double)c.blue, (double)c.alpha},
                4);
        }
    }
    in->ordinary = true;
    in->finite = true;
    mtwnVec4 c = Vec(in, 1.0, 1.0, 1.0);
    mtwnVec4 d = Vec(in, 1.0, 1.0, 1.0);
    mtwnQuat qa = {c.x, c.y, c.z, c.w};
    mtwnQuat qb = {d.x, d.y, d.z, d.w};
    mtwnRotationMix rotations;
    bool turned =
        mtwnMakeRotationMix(qa, qb, (mtwnRotationPath)Below(in, 3), &rotations) == mtwn_success;
    if (turned)
    {
        for (size_t i = 0; i < sizeof s_progress / sizeof s_progress[0]; ++i)
        {
            mtwnQuat q = {0};
            if (mtwnMixRotation(&rotations, s_progress[i], &q) != mtwn_success)
            {
                Fail("a rotation mix refused", s_progress[i]);
            }
            double norm = sqrt((double)q.x * (double)q.x + (double)q.y * (double)q.y +
                               (double)q.z * (double)q.z + (double)q.w * (double)q.w);
            if (!(fabs(norm - 1.0) < 1e-5))
            {
                Fail("a rotation's length", norm);
            }
        }
    }
    if (Finite4((double)a.x, (double)a.y, (double)a.z, (double)a.w))
    {
        FarColors(from);
        Conversions(from);
    }
    ForgedTurns(in, coloured ? &colors : NULL, turned ? &rotations : NULL);
    in->ordinary = true;
    in->finite = true;
    double angles[3];
    Draw(in, angles, 3, (const double[]){720.0, 720.0, 2.0}, false);
    // Every method and one past them, so an unknown one is refused.
    mtwnAngleMethod method = (mtwnAngleMethod)Below(in, 6);
    double angle = 0.0;
    mtwnResult angled = mtwnMixAngle(angles[0], angles[1], method, angles[2], &angle);
    bool takes = method <= mtwn_angleDecreasing && isfinite(angles[0]) && isfinite(angles[1]) &&
                 isfinite(angles[2]);
    if ((angled == mtwn_success) != takes)
    {
        Fail("an angle's refusal", (double)angled);
    }
    // Finite between the ends, however far apart; past them it may pass the
    // doubles to an infinity, never to a NaN.
    bool between = angles[2] >= 0.0 && angles[2] <= 1.0;
    if (angled == mtwn_success && (between ? !isfinite(angle) : isnan(angle)))
    {
        Fail("an angle", angle);
    }
    Integers(angles);
    in->ordinary = true;
    in->finite = true;
    mtwnPunch punch;
    double punchParams[3];
    Draw(in, punchParams, 3, (const double[]){20.0, 2.0, 4.0}, true);
    double duration = punchParams[1];
    if (mtwnMakePunch(punchParams[0], duration, punchParams[2], &punch) == mtwn_success)
    {
        double times[] = {-1.0, 0.0, 0.25 * duration, 0.5 * duration, duration, duration + 1.0};
        for (int i = 0; i < 6; ++i)
        {
            double f = 0.0;
            bool rests = i == 0 || i == 1 || i >= 4;
            if (mtwnSamplePunch(&punch, times[i], &f) != mtwn_success || isnan(f) ||
                fabs(f) > 1.0 || (rests && f != 0.0))
            {
                Fail("a punch", f);
            }
        }
        ForgedSignals(in, &punch, NULL);
    }
    in->ordinary = true;
    in->finite = true;
    mtwnShake shake;
    double shakeParams[3];
    Draw(in, shakeParams, 3, (const double[]){30.0, 2.0, 4.0}, true);
    if (mtwnMakeShake(shakeParams[0], shakeParams[1], shakeParams[2], Byte(in), &shake) ==
        mtwn_success)
    {
        for (uint32_t channel = 0; channel < 4; ++channel)
        {
            double seconds = Param(in, 3.0);
            double f = 0.0;
            mtwnResult sampled = mtwnSampleShake(&shake, channel, seconds, &f);
            if ((sampled == mtwn_success) == isnan(seconds) ||
                (sampled == mtwn_success && (isnan(f) || fabs(f) > 1.0)))
            {
                Fail("a shake", f);
            }
        }
        ForgedSignals(in, NULL, &shake);
    }
    Zooms(in);
}

// A monotone segment's value lies between its keyframes' in every
// channel.
static void CheckMonotone(const Bytes* in, const mtwnKeyframe* keys, uint32_t count,
                          uint8_t channels, double progress, const double value[4])
{
    if (!in->ordinary || count < 2 || progress < 0.0 || progress > 1.0)
    {
        return;
    }
    uint32_t i = 0;
    while (i + 2 < count && keys[i + 1].offset <= progress)
    {
        ++i;
    }
    for (int c = 0; c < channels && keys[i].kind == mtwn_segmentMonotone; ++c)
    {
        double a = (double)(&keys[i].value.x)[c];
        double b = (double)(&keys[i + 1].value.x)[c];
        double slack = 8.0 * DBL_EPSILON * fmax(fabs(a), fabs(b));
        if (value[c] < fmin(a, b) - slack || value[c] > fmax(a, b) + slack)
        {
            Fail("a monotone segment's value", value[c]);
        }
    }
}

// A path and a track as a host that changed their arrays after making
// them leaves them: rounds of bytes written over the keyframes and the
// lengths and the keyframes' linear() points, from a generator seeded by
// the section's own input so it consumes no more, the structs (their
// count, channels and pointers) kept, and so what a host gives an easing
// to reference (its function, its context, linear()'s points and their
// count), which no call can check. Each sample,
// direction and angle then refuses or gives some value; neither reads
// past the arrays nor is undefined, which the sanitizers check.
static void Tampered(const Bytes* in, size_t from, mtwnKeyframe* keys, uint32_t count,
                     double* lengths, const mtwnPath* path, double* trackLengths,
                     const mtwnTrack* track, mtwnLinearPoint* points, size_t pointBytes)
{
    uint64_t state = 0x9E3779B97F4A7C15u;
    for (size_t i = from; i < in->at; ++i)
    {
        state = (state ^ in->data[i]) * 0x100000001B3u;
    }
    for (int round = 0; round < 4; ++round)
    {
        for (int write = 0; write < 12; ++write)
        {
            state = state * 6364136223846793005u + 1442695040888963407u;
            uint64_t bits = state >> 11;
            uint32_t where = (uint32_t)(bits % 4);
            uint8_t byte = (uint8_t)(bits >> 8);
            if (where == 3)
            {
                ((uint8_t*)points)[(bits >> 16) % pointBytes] = byte;
            }
            else if (where == 0 || (where == 1 && path == NULL) || (where == 2 && track == NULL))
            {
                size_t at = (bits >> 16) % (count * sizeof *keys);
                size_t within = at % sizeof *keys;
                size_t pointers = offsetof(mtwnKeyframe, easing) + offsetof(mtwnEasing, function);
                size_t past =
                    offsetof(mtwnKeyframe, easing) + offsetof(mtwnEasing, count) + sizeof(uint32_t);
                if (within < pointers || within >= past)
                {
                    ((uint8_t*)keys)[at] = byte;
                }
            }
            else
            {
                double* tampered = where == 1 ? lengths : trackLengths;
                ((uint8_t*)tampered)[(bits >> 16) % (count * sizeof *tampered)] = byte;
            }
        }
        for (size_t i = 0; i < sizeof s_progress / sizeof s_progress[0]; ++i)
        {
            double value[4];
            double tangent[4];
            double angle = 0.0;
            mtwnVec4 v = {0};
            if (path != NULL)
            {
                (void)mtwnSamplePath(path, s_progress[i], value, tangent);
                (void)mtwnComputePathDirection(path, s_progress[i], value);
                (void)mtwnComputePathAngle(path, s_progress[i], &angle);
            }
            if (track != NULL)
            {
                (void)mtwnSampleTrack(track, s_progress[i], &v);
            }
        }
    }
}

static void Paths(Bytes* in)
{
    size_t from = in->at;
    in->ordinary = true;
    in->finite = true;
    mtwnKeyframe keys[6];
    memset(keys, 0, sizeof keys);
    uint32_t count = Below(in, 7);
    for (uint32_t k = 0; k < count; ++k)
    {
        keys[k].offset = k == 0 ? 0.0 : (k + 1 == count ? 1.0 : Param(in, 1.0));
        keys[k].value = Vec(in, 100.0, 100.0, 1.0);
        keys[k].in = Vec(in, 100.0, 0.0, 0.0);
        keys[k].out = Vec(in, 100.0, 0.0, 0.0);
        keys[k].easing = mtwnMakeLinearEasing();
        keys[k].kind = (mtwnSegmentKind)Below(in, 5);
    }
    // Every other keyframe eased by linear() over points of its own, set
    // without drawing, so the tampering changes points a sample reads.
    mtwnLinearPoint points[6][4];
    for (uint32_t k = 1; k < count; k += 2)
    {
        const mtwnLinearPoint shape[4] = {{0.0, 0.0}, {0.25, 0.4}, {0.75, 0.7}, {1.0, 1.0}};
        memcpy(points[k], shape, sizeof shape);
        if (mtwnMakeLinearPointsEasing(points[k], 4, &keys[k].easing) != mtwn_success)
        {
            Fail("a linear() easing", 0.0);
        }
    }
    double lengths[6];
    mtwnPath path;
    bool made = false;
    uint8_t channels = (uint8_t)(1 + Below(in, 4));
    bool even = Below(in, 2) == 0;
    if (mtwnMakePath(keys, count, channels, Param(in, 1.0), even ? lengths : NULL, &path) ==
        mtwn_success)
    {
        made = true;
        for (size_t i = 0; i < sizeof s_progress / sizeof s_progress[0]; ++i)
        {
            double value[4];
            double tangent[4];
            if (mtwnSamplePath(&path, s_progress[i], value, tangent) != mtwn_success)
            {
                Fail("a path's sample refused", s_progress[i]);
                continue;
            }
            CheckEach(in, "a path's value", value, 4);
            CheckEach(in, "a path's tangent", tangent, 4);
            if (!even)
            {
                CheckMonotone(in, keys, count, channels, s_progress[i], value);
            }
            // Its direction is a unit vector wherever the path is finite.
            double direction[4] = {0};
            if (mtwnComputePathDirection(&path, s_progress[i], direction) != mtwn_success)
            {
                Fail("a path's direction refused", s_progress[i]);
            }
            double norm = 0.0;
            for (int c = 0; c < 4; ++c)
            {
                norm += direction[c] * direction[c];
            }
            if (in->ordinary && !(fabs(norm - 1.0) <= 1e-12))
            {
                Fail("a path's direction", norm);
            }
        }
    }
    mtwnTrackDef def = mtwnDefaultTrackDef((mtwnValueKind)Below(in, 11));
    def.alpha = Param(in, 1.0);
    def.colorSpace = (mtwnColorSpace)Below(in, 4);
    def.hueMethod = (mtwnHueMethod)Below(in, 4);
    def.angleMethod = (mtwnAngleMethod)Below(in, 4);
    def.rotationPath = (mtwnRotationPath)Below(in, 2);
    if (def.kind == mtwn_valueRotation)
    {
        for (uint32_t k = 0; k < count; ++k)
        {
            keys[k].value = (mtwnVec4){0.0f, (float)Param(in, 1.0), 0.0f, 1.0f};
        }
    }
    double trackLengths[6];
    mtwnSegmentMix mixes[6];
    mtwnTrack track;
    bool tracked = false;
    if (mtwnMakeTrack(keys, count, &def, Below(in, 2) == 0 ? trackLengths : NULL, mixes, &track) ==
        mtwn_success)
    {
        tracked = true;
        for (size_t i = 0; i < sizeof s_progress / sizeof s_progress[0]; ++i)
        {
            mtwnVec4 v = {0};
            if (mtwnSampleTrack(&track, s_progress[i], &v) != mtwn_success)
            {
                Fail("a track's sample refused", s_progress[i]);
                continue;
            }
            CheckEach(in, "a track's value",
                      (const double[]){(double)v.x, (double)v.y, (double)v.z, (double)v.w}, 4);
        }
    }
    if (made || tracked)
    {
        Tampered(in, from, keys, count, lengths, made ? &path : NULL, trackLengths,
                 tracked ? &track : NULL, &points[0][0], sizeof points);
    }
}

static void Staggers(Bytes* in)
{
    in->ordinary = true;
    in->finite = true;
    mtwnStagger stagger = mtwnDefaultStagger();
    stagger.start = Param(in, 2.0);
    stagger.spacing = Param(in, 0.5);
    stagger.pointX = Param(in, 8.0);
    stagger.pointY = Param(in, 8.0);
    stagger.origin = (mtwnStaggerOrigin)Below(in, 7);
    stagger.index = Below(in, 40);
    stagger.columns = Below(in, 8);
    stagger.axis = (mtwnStaggerAxis)Below(in, 4);
    stagger.spacingKind = (mtwnStaggerSpacing)Below(in, 3);
    stagger.seed = Byte(in);
    if (Below(in, 3) == 0)
    {
        (void)mtwnMakePowerEasing((mtwnEaseMode)Below(in, 4), 2.0, &stagger.easing);
    }
    double offsets[40];
    uint32_t count = Below(in, 41);
    if (mtwnComputeStagger(&stagger, count, offsets) == mtwn_success)
    {
        for (uint32_t i = 0; i < count; ++i)
        {
            Check(in, "a stagger's offset", offsets[i]);
        }
    }
}

// A time or a duration: Param's draws, but where Param gives 1e300 the
// byte's high bits pick one of the doubles' ends (1e300 for 0): the
// smallest subnormal, 1e-308 and the smallest normal double, 1e308,
// 2^1000 and the largest double, and their negatives. It takes the same
// bytes as Param.
static double TimeParam(Bytes* in, double scale)
{
    size_t at = in->at;
    uint32_t b = Byte(in);
    in->at = at;
    double p = Param(in, scale);
    if (b % 16 != 12)
    {
        return p;
    }
    static const double ends[16] = {1e300,     0x1p-1074, 1e-308,     DBL_MIN, 1e308,    0x1p1000,
                                    DBL_MAX,   -1e300,    -0x1p-1074, -1e-308, -DBL_MIN, -1e308,
                                    -0x1p1000, -DBL_MAX,  1e300,      -1e300};
    return ends[b / 16];
}

// TimeParam, positive when ordinary.
static double TimePositive(Bytes* in, double scale)
{
    double p = TimeParam(in, scale);
    return in->ordinary && p == p ? fabs(p) : p;
}

// A time on 2^-60, the grid test_crossing_exact.h counts exactly on: a
// byte pair in [-scale, scale].
static double GridParam(Bytes* in, double scale)
{
    uint32_t high = Byte(in);
    uint32_t low = Byte(in);
    double unit = ((double)(high << 8 | low) - 32768.0) / 32768.0;
    return ldexp(round(ldexp(unit * scale, 60)), -60);
}

// A level's reach from its own start, moved past 2^53 with the sweep's
// count unchanged (test_crossing's TestShiftedReach, drawn): a chain of
// outer iterations of 2^-28 to 2^-20 s, an endless 1 s level, an endless
// repeat of 2^-32 to 2^-26 s and, below it or not, up to 2^30 iterations
// of 2^-62 to 2^-55 s, each in any direction, with an instant on the
// deepest level's grid. The 1 s level starts two of its iterations in, or
// an even number more below 2^17: every child time below it is the same
// bits and every parity the same, so each count must be too.
static mtwnCrossings ShiftedCount(mtwnLevel* levels, uint32_t count, const mtwnLeaf* leaf,
                                  double shift, double from, double to, bool closed)
{
    levels[1].timing.delay = -2.0 - shift;
    mtwnPrepareLevels(levels, count, leaf);
    return mtwnCountCrossings(levels, count, leaf, from, to, closed);
}

static void ShiftedCrossings(Bytes* in)
{
    mtwnLevel levels[4];
    memset(levels, 0, sizeof levels);
    double outer = ldexp(1.0, -20 - (int)Below(in, 9));
    double outerIterations = 1.0 + Below(in, 3);
    const double durations[4] = {outer, 1.0, ldexp(1.0, -26 - (int)Below(in, 7)),
                                 ldexp(1.0, -55 - (int)Below(in, 8))};
    // Each byte drawn in turn: the order of a call's operands is unspecified.
    uint32_t deepest = Byte(in);
    deepest = deepest << 8 | Byte(in);
    deepest = deepest << 8 | Byte(in);
    deepest = deepest << 6 | Below(in, 64);
    const double iterations[4] = {outerIterations, HUGE_VAL, HUGE_VAL, 1.0 + (double)deepest};
    for (int i = 0; i < 4; ++i)
    {
        levels[i].timing = mtwnDefaultTiming();
        levels[i].timing.fill = mtwn_fillBoth;
        levels[i].timing.duration = durations[i];
        levels[i].timing.iterations = iterations[i];
        levels[i].timing.direction = (mtwnDirection)Below(in, 4);
    }
    bool deep = Below(in, 4) != 0;
    uint32_t count = deep ? 4u : 3u;
    mtwnLeaf leaf;
    memset(&leaf, 0, sizeof leaf);
    leaf.kind = mtwn_leafInstant;
    leaf.at = (deep ? durations[3] / 2.0 : durations[2] / 16.0) * (1.0 + Below(in, 64));
    uint32_t half = Byte(in);
    half = half << 7 | Below(in, 128);
    double shift = 2.0 * (1.0 + (double)half);
    // Ends on 1/64 of an outer iteration, from one before its start to one
    // past its end.
    uint32_t span = 64u * (uint32_t)(outerIterations + 2.0);
    double ends[2];
    for (int k = 0; k < 2; ++k)
    {
        uint32_t at = Byte(in);
        at = at << 8 | Byte(in);
        ends[k] = ((double)(at % span) - 64.0) * outer / 64.0;
    }
    double from = ends[0];
    double to = ends[1];
    bool closed = Below(in, 2) == 0;
    mtwnCrossings base = ShiftedCount(levels, count, &leaf, 0.0, from, to, closed);
    mtwnCrossings moved = ShiftedCount(levels, count, &leaf, shift, from, to, closed);
    if (memcmp(&base, &moved, sizeof base) != 0)
    {
        Fail("a crossing count changed by moving a level's reach from its start",
             (moved.same - base.same) + (moved.opposite - base.opposite));
    }
}

// A level's marks, or a node's iteration starts, from an iteration start
// small or past 2^52, every direction, either sign of rate, repeat delays
// or none, swept between drawn times: each count the exact one or within
// its ends' windows, none negative, and the sum of its halves'.
static void Crossings(Bytes* in)
{
    static const double durations[4] = {1.0, 0.25, 3.0, 0x1p-10};
    static const double rates[4] = {1.0, -1.0, 2.0, -0.5};
    ExactCase c;
    memset(&c, 0, sizeof c);
    double d = durations[Below(in, 4)];
    bool endless = Below(in, 5) == 0;
    c.timing = mtwnDefaultTiming();
    c.timing.fill = mtwn_fillBoth;
    c.timing.duration = d;
    c.timing.iterations = endless ? HUGE_VAL : fabs(GridParam(in, 40.0));
    c.timing.iterationStart =
        Below(in, 2) == 0 ? floor(ldexp(1.0 + fabs(GridParam(in, 1.0)), 52 + (int)Below(in, 4)))
                          : fabs(GridParam(in, 64.0));
    // An endless node runs at a positive rate only.
    uint32_t rate = Below(in, 4);
    c.timing.playbackRate = endless ? fabs(rates[rate]) : rates[rate];
    c.timing.direction = (mtwnDirection)Below(in, 4);
    uint32_t r = Below(in, 3);
    c.timing.repeatDelay = r == 0 ? 0.0 : (r == 1 ? d / 4.0 : fabs(GridParam(in, d)));
    c.timing.delay = GridParam(in, 1.0);
    c.marks = Below(in, 2) == 0;
    c.mark = ldexp(round(ldexp(d * (0.001 + 0.998 * fabs(GridParam(in, 1.0))), 60)), -60);
    if (mtwnValidateTiming(&c.timing) != mtwn_success)
    {
        return;
    }
    mtwnTimingResult result;
    (void)mtwnComputeTiming(&c.timing, 0.0, false, &result);
    c.active = result.activeDuration;
    double span = (isinf(c.active) ? 40.0 * (d + c.timing.repeatDelay) : c.active) + 2.0;
    mtwnLevel level[1];
    mtwnLeaf leaf;
    uint32_t count = 0;
    ExactSetUp(&c, level, &leaf, &count);
    double a = c.timing.delay - 1.0 + span * fabs(GridParam(in, 1.0));
    double b = a + (d + c.timing.repeatDelay) * 6.0 * fabs(GridParam(in, 1.0));
    double e = b + (d + c.timing.repeatDelay) * 6.0 * fabs(GridParam(in, 1.0));
    a = ldexp(round(ldexp(a, 60)), -60);
    b = ldexp(round(ldexp(b, 60)), -60);
    e = ldexp(round(ldexp(e, 60)), -60);
    bool closed = Below(in, 2) == 0;
    const double ends[2][3] = {{a, b, e}, {e, b, a}};
    for (int w = 0; w < 2; ++w)
    {
        mtwnCrossings got;
        mtwnCrossings exact;
        ExactVerdict v =
            ExactCheck(&c, level, count, &leaf, ends[w][0], ends[w][2], closed, &got, &exact);
        mtwnCrossings first =
            mtwnCountCrossings(level, count, &leaf, ends[w][0], ends[w][1], closed);
        if (w == 1 && closed && ends[w][0] == ends[w][1] && ends[w][1] != ends[w][2])
        {
            // A closed count at one time is a sweep from no time, which
            // takes its point forwards; the sweep swaps it where its
            // player runs back (src/sweep.c). Within this sweep back the
            // point is crossed backwards, as the whole sweep counts it.
            // Where the sweep's ends are one time too, the whole sweep is
            // that same count at one time, taken forwards, and so is its
            // first half.
            first = (mtwnCrossings){first.opposite, first.same};
        }
        mtwnCrossings second =
            mtwnCountCrossings(level, count, &leaf, ends[w][1], ends[w][2], false);
        if (v == s_exactWrong)
        {
            Fail("a crossing count off the exact one outside its ends' windows",
                 got.same + got.opposite);
        }
        if (got.same < 0.0 || got.opposite < 0.0)
        {
            Fail("a negative crossing count", got.same + got.opposite);
        }
        if (got.same != first.same + second.same ||
            got.opposite != first.opposite + second.opposite)
        {
            Fail("a crossing count not the sum of its halves'", got.same + got.opposite);
        }
    }
}

// A timing of drawn fields, wild ones included: computed exactly when
// mtwnValidateTiming takes it and the local time is neither NaN nor
// negative infinity, leaving the result otherwise; computed, by Web
// Animations' ranges: an active duration and end time, progress within
// the iteration and directed from 0 to 1, a whole iteration from the
// start's, and every progress resolved, the eased one too, where the
// active time is.
static void Timings(Bytes* in)
{
    in->ordinary = true;
    in->finite = true;
    mtwnTiming timing = mtwnDefaultTiming();
    timing.delay = TimeParam(in, 4.0);
    timing.endDelay = TimeParam(in, 4.0);
    timing.iterationStart = Positive(in, 3.0);
    timing.iterations = Positive(in, 4.0);
    timing.duration = TimePositive(in, 3.0);
    timing.repeatDelay = TimePositive(in, 1.0);
    timing.playbackRate = Param(in, 3.0);
    timing.fill = (mtwnFill)Below(in, 5);
    timing.direction = (mtwnDirection)Below(in, 5);
    timing.alternateEasing = (mtwnAlternateEasing)Below(in, 3);
    if (Below(in, 3) == 0)
    {
        double p[2];
        Draw(in, p, 2, (const double[]){4.0, 4.0}, false);
        (void)mtwnMakeCubicBezierEasing(0.5, p[0], 0.5, p[1], &timing.easing);
    }
    double local = TimeParam(in, 20.0);
    bool backwards = Below(in, 2) == 1;
    bool valid = mtwnValidateTiming(&timing) == mtwn_success;
    mtwnTimingResult r;
    memset(&r, 0x5A, sizeof r);
    mtwnTimingResult untouched = r;
    mtwnResult computed = mtwnComputeTiming(&timing, local, backwards, &r);
    if ((computed == mtwn_success) != (valid && !isnan(local) && local != -HUGE_VAL) ||
        (computed != mtwn_success && memcmp(&r, &untouched, sizeof r) != 0))
    {
        Fail("a timing's refusal", local);
        return;
    }
    if (computed != mtwn_success)
    {
        return;
    }
    bool active = !isnan(r.activeTime);
    if (!((uint32_t)r.phase <= mtwn_phaseAfter) || isnan(r.activeDuration) || isnan(r.endTime) ||
        (active &&
         (isnan(r.overallProgress) || isnan(r.simpleProgress) || isnan(r.directedProgress) ||
          isnan(r.iteration) || isnan(r.transformedProgress))) ||
        (!isnan(r.simpleProgress) && !(r.simpleProgress >= 0.0 && r.simpleProgress <= 1.0)) ||
        (!isnan(r.directedProgress) && !(r.directedProgress >= 0.0 && r.directedProgress <= 1.0)) ||
        (isfinite(r.iteration) && r.iteration != floor(r.iteration)) ||
        r.iteration < floor(timing.iterationStart))
    {
        Fail("a timing outside Web Animations' ranges", local);
    }
}

// A rough easing of drawn fields: made exactly when its count, strength,
// taper and flags are within the header's, leaving the points otherwise;
// made, its points run from (0, 0) to (1, 1) with inputs in order, its
// outputs within 0 and 1 when clamped or rising, never back when rising,
// and its samples finite.
static void Roughs(Bytes* in)
{
    in->ordinary = true;
    in->finite = true;
    mtwnRoughDef def = {0};
    if (Below(in, 2) == 0)
    {
        (void)mtwnMakePowerEasing((mtwnEaseMode)Below(in, 4), 3.0, &def.shape);
    }
    def.strength = Param(in, 1.0);
    for (int i = 0; i < 8; ++i)
    {
        def.seed = def.seed << 8 | Byte(in);
    }
    def.taper = (mtwnRoughTaper)Below(in, 5);
    def.flags = (mtwnRoughFlags)Below(in, 9);
    uint32_t count = Below(in, 34);
    mtwnLinearPoint points[33];
    memset(points, 0x5A, sizeof points);
    mtwnLinearPoint untouched[33];
    memcpy(untouched, points, sizeof points);
    mtwnEasing e;
    mtwnResult made = mtwnMakeRoughEasing(&def, points, count, &e);
    bool takes = count >= 2 && def.strength >= 0.0 && isfinite(def.strength) &&
                 (uint32_t)def.taper <= mtwn_roughTaperBoth && (uint32_t)def.flags <= 7u;
    if ((made == mtwn_success) != takes ||
        (made != mtwn_success && memcmp(points, untouched, sizeof points) != 0))
    {
        Fail("a rough easing's refusal", def.strength);
        return;
    }
    if (made != mtwn_success)
    {
        return;
    }
    bool bounded = (def.flags & (mtwn_roughClamp | mtwn_roughRising)) != 0;
    bool rising = (def.flags & mtwn_roughRising) != 0;
    bool fine = points[0].input == 0.0 && points[0].output == 0.0 &&
                points[count - 1].input == 1.0 && points[count - 1].output == 1.0;
    for (uint32_t i = 1; i < count; ++i)
    {
        fine = fine && points[i].input >= points[i - 1].input && isfinite(points[i].output) &&
               (!bounded || (points[i].output >= 0.0 && points[i].output <= 1.0)) &&
               (!rising || points[i].output >= points[i - 1].output);
    }
    if (!fine)
    {
        Fail("a rough easing's points", (double)count);
    }
    for (size_t i = 0; i < sizeof s_progress / sizeof s_progress[0]; ++i)
    {
        (void)Eased(&e, s_progress[i], false);
    }
}

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);

int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size)
{
    Bytes in = {data, size, 0, true, true};
    s_bad = false;
#ifdef MTWN_FUZZ_FIT
    // The other sections are fuzz_values'.
    (void)Springs;
    (void)Decays;
    (void)Values;
    (void)Paths;
    (void)Staggers;
    (void)Timings;
    (void)Roughs;
    (void)Crossings;
    (void)ShiftedCrossings;
    // One input in sixteen may run one fit to its limit.
    bool deep = Below(&in, 16) == 0;
    while (in.at < in.size)
    {
        Easings(&in, true, &deep);
    }
#else
    while (in.at < in.size)
    {
        switch (Below(&in, 6))
        {
        case 0:
            Easings(&in, false, NULL);
            break;
        case 1:
            Springs(&in);
            break;
        case 2:
            Decays(&in);
            break;
        case 3:
            Values(&in);
            break;
        case 4:
            Paths(&in);
            break;
        default:
            Staggers(&in);
            Timings(&in);
            Roughs(&in);
            Crossings(&in);
            ShiftedCrossings(&in);
            break;
        }
    }
#endif
    if (s_bad)
    {
        __builtin_trap();
    }
    return 0;
}

#ifndef MTWN_FUZZING
// The random inputs after the seeds: a fit's, at its limit, costs a
// thousand times the rest, so the fit's replay takes 10 of them and its
// dense test (`test_fuzz_fit dense`) 50.
#ifdef MTWN_FUZZ_FIT
#include "generated/fuzz_seeds_fit.h"
enum
{
    s_randomInputs = 10,
    s_denseInputs = 50
};
#else
#include "generated/fuzz_seeds_values.h"
enum
{
    s_randomInputs = 2000,
    s_denseInputs = 2000
};
#endif

// In the test suite: the committed seeds (tools/fuzz_seeds.py), one per
// edge a campaign reached, then a fixed set of random inputs
// (xorshift64).
int main(int argc, char** argv)
{
    bool dense = argc == 2 && strcmp(argv[1], "dense") == 0;
    if (argc > 2 || (argc == 2 && !dense))
    {
        printf("usage: %s [dense]\n", argv[0]);
        return 2;
    }
    int inputs = dense ? s_denseInputs : s_randomInputs;
    uint32_t begin = 0;
    for (size_t k = 0; k < sizeof s_seedEnds / sizeof s_seedEnds[0]; ++k)
    {
        (void)LLVMFuzzerTestOneInput(s_seedBytes + begin, s_seedEnds[k] - begin);
        begin = s_seedEnds[k];
    }
    uint64_t state = 0x2545F4914F6CDD1Du;
    static uint8_t input[512];
    for (int n = 0; n < inputs; ++n)
    {
        size_t size = 16 + (size_t)(n * 29 % 480);
        for (size_t i = 0; i < size; ++i)
        {
            state ^= state << 13;
            state ^= state >> 7;
            state ^= state << 17;
            input[i] = (uint8_t)(state >> 56);
        }
        (void)LLVMFuzzerTestOneInput(input, size);
    }
    return 0;
}
#endif
