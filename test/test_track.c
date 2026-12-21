// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Tracks: each value kind over
// keyframes against the values layer it is built from: paths, the
// integer and discrete rules, angles unwrapped, colors and rotations
// mixed per segment, rotations as glTF's normalized cubics.

#include "test_harness.h"
#include "test_values.h"

#include "maul-tween/path.h"

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

static const double s_pi = 3.141592653589793;

static mtwnKeyframe Key(double offset, mtwnVec4 value, mtwnSegmentKind kind)
{
    mtwnKeyframe k;
    memset(&k, 0, sizeof k);
    k.offset = offset;
    k.value = value;
    k.easing = mtwnMakeLinearEasing();
    k.kind = kind;
    return k;
}

static bool Same(mtwnVec4 a, mtwnVec4 b)
{
    return a.x == b.x && a.y == b.y && a.z == b.z && a.w == b.w;
}

static void TestNumbers(void)
{
    mtwnKeyframe keys[3] = {Key(0.0, (mtwnVec4){0, 1, 0, 0}, mtwn_segmentCatmullRom),
                            Key(0.4, (mtwnVec4){2, -1, 0, 0}, mtwn_segmentCatmullRom),
                            Key(1.0, (mtwnVec4){3, 4, 0, 0}, mtwn_segmentCatmullRom)};
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueVec2);
    mtwnTrack track;
    CHECK(mtwnMakeTrack(keys, 3, &def, NULL, NULL, &track) == mtwn_success, "a vector track");
    mtwnPath path;
    CHECK(mtwnMakePath(keys, 3, 2, 0.5, NULL, &path) == mtwn_success, "its path");
    int same = 1;
    for (int k = -10; k <= 110; ++k)
    {
        double v[4];
        SamplePath(&path, k / 100.0, v, NULL);
        mtwnVec4 got = SampleTrack(&track, k / 100.0);
        same &= got.x == (float)v[0] && got.y == (float)v[1] && got.z == 0.0f && got.w == 0.0f;
    }
    CHECK(same, "a vector track is its path");
    mtwnKeyframe count[2] = {Key(0.0, (mtwnVec4){0, 0, 0, 0}, mtwn_segmentLinear),
                             Key(1.0, (mtwnVec4){3, 0, 0, 0}, mtwn_segmentLinear)};
    def = mtwnDefaultTrackDef(mtwn_valueInteger);
    CHECK(mtwnMakeTrack(count, 2, &def, NULL, NULL, &track) == mtwn_success, "an integer track");
    CHECK(SampleTrack(&track, 0.5).x == 2.0f && SampleTrack(&track, 0.4).x == 1.0f,
          "rounded to nearest, ties away from zero");
    count[1].value.x = -3.0f;
    CHECK(mtwnMakeTrack(count, 2, &def, NULL, NULL, &track) == mtwn_success &&
              SampleTrack(&track, 0.5).x == -2.0f,
          "below zero too");
}

// Keyframes at offsets that are sums with rounding (0.1 + 0.2 is
// 0.30000000000000004): each segment kind gives the keyframes' own values
// at their offsets (anime.js 4.5.0 fixed floating-point errors in keyframe
// arrays).
static void TestKeyframeOffsets(void)
{
    const double offsets[5] = {0.0, 0.1, 0.1 + 0.2, 0.1 + 0.2 + 0.4, 1.0};
    const float values[5] = {3.0f, -7.0f, 11.5f, 0.25f, 9.0f};
    int wrong = 0;
    for (mtwnSegmentKind kind = mtwn_segmentLinear; kind <= mtwn_segmentMonotone; ++kind)
    {
        mtwnKeyframe keys[5];
        for (int i = 0; i < 5; ++i)
        {
            keys[i] = Key(offsets[i], (mtwnVec4){values[i], 0, 0, 0}, kind);
        }
        mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueScalar);
        mtwnTrack track;
        CHECK(mtwnMakeTrack(keys, 5, &def, NULL, NULL, &track) == mtwn_success, "a track");
        for (int i = 0; i < 5; ++i)
        {
            wrong += SampleTrack(&track, offsets[i]).x != values[i];
        }
    }
    CHECK(wrong == 0, "each keyframe's value at its offset");
}

// A track's sample past the floats' range is held at the nearest finite
// float, as a target's value is: a back out of 100
// takes 0 to 3e38 near 4e39.
static void TestSamplePastFloats(void)
{
    mtwnKeyframe keys[2] = {Key(0.0, (mtwnVec4){0, 0, 0, 0}, mtwn_segmentLinear),
                            Key(1.0, (mtwnVec4){3e38f, -3e38f, 0, 0}, mtwn_segmentLinear)};
    CHECK(mtwnMakeBackEasing(mtwn_easeOut, 100.0, &keys[0].easing) == mtwn_success, "a back out");
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueVec2);
    mtwnTrack track;
    CHECK(mtwnMakeTrack(keys, 2, &def, NULL, NULL, &track) == mtwn_success, "a track");
    mtwnVec4 half = SampleTrack(&track, 0.5);
    CHECK(half.x == 0x1.fffffep127f && half.y == -0x1.fffffep127f, "held at the bounds");
}

// Infinite past progress 0.3, as a host's easing may give: equal
// keyframes hold their value exactly, every segment kind, and other ones
// stay finite, a scale above 0.
static double s_farSign = 1.0;

static double Far(void* context, double progress)
{
    (void)context;
    return progress > 0.3 ? s_farSign * HUGE_VAL : progress;
}

static void TestHostInfinity(void)
{
    static const mtwnValueKind s_kinds[4] = {mtwn_valueScalar, mtwn_valueVec2, mtwn_valueScale,
                                             mtwn_valueRotation};
    static const mtwnVec4 s_a[4] = {
        {3.0f, 0, 0, 0}, {3.0f, -2.0f, 0, 0}, {2.0f, 0, 0, 0}, {0, 0, 0.6f, 0.8f}};
    static const mtwnVec4 s_b[4] = {
        {10.0f, 0, 0, 0}, {10.0f, 5.0f, 0, 0}, {4.0f, 0, 0, 0}, {0, 0.6f, 0, 0.8f}};
    int moved = 0;
    int infinite = 0;
    for (int sign = 0; sign < 2; ++sign)
    {
        s_farSign = sign == 0 ? 1.0 : -1.0;
        for (int k = 0; k < 4; ++k)
        {
            for (int segment = mtwn_segmentLinear; segment <= mtwn_segmentMonotone; ++segment)
            {
                for (int equal = 0; equal < 2; ++equal)
                {
                    mtwnKeyframe keys[2] = {
                        Key(0.0, s_a[k], (mtwnSegmentKind)segment),
                        Key(1.0, equal ? s_a[k] : s_b[k], (mtwnSegmentKind)segment)};
                    if (segment == mtwn_segmentBezier)
                    {
                        keys[0].out = keys[1].in = keys[0].value;
                    }
                    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Far, NULL, &keys[0].easing) ==
                              mtwn_success,
                          "a host easing");
                    mtwnTrackDef def = mtwnDefaultTrackDef(s_kinds[k]);
                    mtwnTrack track;
                    mtwnSegmentMix mixes[2];
                    CHECK(mtwnMakeTrack(keys, 2, &def, NULL,
                                        s_kinds[k] == mtwn_valueRotation ? mixes : NULL,
                                        &track) == mtwn_success,
                          "a track");
                    mtwnVec4 v = SampleTrack(&track, 0.5);
                    moved += equal && !Same(v, s_a[k]);
                    infinite += !isfinite(v.x) || !isfinite(v.y) || !isfinite(v.z) ||
                                !isfinite(v.w) || (s_kinds[k] == mtwn_valueScale && !(v.x > 0.0f));
                }
            }
        }
    }
    CHECK(moved == 0, "a host's infinity: equal keyframes hold, every segment kind");
    CHECK(infinite == 0, "a host's infinity: every sample finite, a scale above 0");
}

static void TestDiscrete(void)
{
    mtwnKeyframe keys[3] = {Key(0.0, (mtwnVec4){4, 0, 0, 0}, mtwn_segmentLinear),
                            Key(0.5, (mtwnVec4){9, 0, 0, 0}, mtwn_segmentStep),
                            Key(1.0, (mtwnVec4){2, 0, 0, 0}, mtwn_segmentLinear)};
    CHECK(mtwnMakePowerEasing(mtwn_easeIn, 2.0, &keys[0].easing) == mtwn_success, "quad");
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueDiscrete);
    mtwnTrack track;
    CHECK(mtwnMakeTrack(keys, 3, &def, NULL, NULL, &track) == mtwn_success, "a discrete track");
    // Eased 1/2 of the first segment is its local sqrt(1/2).
    double flip = 0.5 * sqrt(0.5);
    CHECK(SampleTrack(&track, flip - 1e-9).x == 4.0f && SampleTrack(&track, flip + 1e-9).x == 9.0f,
          "a linear segment flips at an eased 1/2");
    CHECK(SampleTrack(&track, 0.99).x == 9.0f && SampleTrack(&track, 1.0).x == 2.0f,
          "a step holds to its end");
    keys[0].easing = mtwnMakeLinearEasing();
    CHECK(mtwnMakeTrack(keys, 3, &def, NULL, NULL, &track) == mtwn_success &&
              SampleTrack(&track, 0.25).x == 9.0f,
          "at exactly 1/2 the end, as Web Animations steps it");
    keys[0].kind = mtwn_segmentBezier;
    CHECK(mtwnMakeTrack(keys, 3, &def, NULL, NULL, &track) == mtwn_errorInvalid,
          "no Bezier for discrete values");
}

static void TestAngles(void)
{
    float deg = (float)(s_pi / 180.0);
    mtwnKeyframe keys[3] = {Key(0.0, (mtwnVec4){350 * deg, 0, 0, 0}, mtwn_segmentLinear),
                            Key(0.5, (mtwnVec4){10 * deg, 0, 0, 0}, mtwn_segmentBezier),
                            Key(1.0, (mtwnVec4){30 * deg, 0, 0, 0}, mtwn_segmentLinear)};
    keys[1].out = (mtwnVec4){15 * deg, 0, 0, 0};
    keys[2].in = (mtwnVec4){25 * deg, 0, 0, 0};
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueAngle);
    mtwnTrack track;
    double lengths[3];
    CHECK(mtwnMakeTrack(keys, 3, &def, lengths, NULL, &track) == mtwn_success,
          "an angle track at constant speed");
    float turn = (float)(2.0 * s_pi);
    CHECK(fabsf(keys[1].value.x - (10 * deg + turn)) <= 1e-6f &&
              fabsf(keys[2].value.x - (30 * deg + turn)) <= 1e-6f,
          "unwrapped in place, the shorter way from each before");
    CHECK(fabsf(keys[1].out.x - (15 * deg + turn)) <= 1e-6f &&
              fabsf(keys[2].in.x - (25 * deg + turn)) <= 1e-6f,
          "the controls moved with their keyframes");
    CHECK(fabs(lengths[2] - 40.0 * (double)deg) <= 1e-5, "40 degrees of travel");
    mtwnVec4 middle = SampleTrack(&track, 0.25);
    CHECK(fabs((double)middle.x - 2.0 * s_pi) <= 1e-5, "a quarter of the way: through 360");
    mtwnKeyframe raw[2] = {Key(0.0, (mtwnVec4){350 * deg, 0, 0, 0}, mtwn_segmentLinear),
                           Key(1.0, (mtwnVec4){10 * deg, 0, 0, 0}, mtwn_segmentLinear)};
    def.angleMethod = mtwn_angleRaw;
    CHECK(mtwnMakeTrack(raw, 2, &def, NULL, NULL, &track) == mtwn_success &&
              raw[1].value.x == 10 * deg,
          "raw angles stay as given");
    // An unknown method is refused, the keyframes as they were, and by
    // another kind too, which reads no method: no correct program passes
    // one.
    def.angleMethod = mtwn_angleDecreasing + 1;
    raw[1].value.x = 370 * deg;
    mtwnTrack kept = track;
    CHECK(mtwnMakeTrack(raw, 2, &def, NULL, NULL, &track) == mtwn_errorInvalid &&
              raw[1].value.x == 370 * deg && memcmp(&kept, &track, sizeof track) == 0,
          "an unknown method refused, nothing changed");
    mtwnTrackDef scalar = mtwnDefaultTrackDef(mtwn_valueScalar);
    scalar.angleMethod = mtwn_angleDecreasing + 1;
    CHECK(mtwnMakeTrack(raw, 2, &scalar, NULL, NULL, &track) == mtwn_errorInvalid,
          "a number track refuses an unknown method too");
}

static void TestColors(void)
{
    mtwnKeyframe keys[3] = {Key(0.0, (mtwnVec4){1, 0, 0, 1}, mtwn_segmentLinear),
                            Key(0.5, (mtwnVec4){0, 0, 1, 1}, mtwn_segmentStep),
                            Key(1.0, (mtwnVec4){0, 1, 0, 0.5f}, mtwn_segmentLinear)};
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueColor);
    mtwnSegmentMix mixes[2];
    mtwnTrack track;
    CHECK(mtwnMakeTrack(keys, 3, &def, NULL, mixes, &track) == mtwn_success, "a color track");
    mtwnColorMix mix;
    CHECK(mtwnMakeColorMix((mtwnColor){1, 0, 0, 1}, (mtwnColor){0, 0, 1, 1}, mtwn_colorOklab,
                           mtwn_hueShorter, &mix) == mtwn_success,
          "a mix");
    mtwnColor want = MixColor(&mix, 0.5);
    mtwnVec4 got = SampleTrack(&track, 0.25);
    CHECK(got.x == want.red && got.y == want.green && got.z == want.blue && got.w == want.alpha,
          "mixed in Oklab per segment");
    CHECK(Same(SampleTrack(&track, 0.75), keys[1].value) &&
              Same(SampleTrack(&track, 1.0), keys[2].value),
          "a step holds, then the last");
    CHECK(mtwnMakeTrack(keys, 3, &def, NULL, NULL, &track) == mtwn_errorInvalid, "no mixes");
    double lengths[3];
    CHECK(mtwnMakeTrack(keys, 3, &def, lengths, mixes, &track) == mtwn_errorInvalid,
          "no constant speed");
    // Alphas outside 0 to 1 at any keyframe, the last too: refused before
    // the mixes of the segments before it are written.
    const float outside[3] = {1.5f, -0.5f, -0x1.0p-149f};
    for (int i = 0; i < 9; ++i)
    {
        mtwnSegmentMix kept[2];
        memset(kept, 0x5A, sizeof kept);
        memcpy(mixes, kept, sizeof kept);
        float alpha = keys[i / 3].value.w;
        keys[i / 3].value.w = outside[i % 3];
        CHECK(mtwnMakeTrack(keys, 3, &def, NULL, mixes, &track) == mtwn_errorInvalid,
              "an alpha outside 0 to 1");
        CHECK(memcmp(mixes, kept, sizeof kept) == 0, "its refusal leaves the mixes as they were");
        keys[i / 3].value.w = alpha;
    }
    keys[0].kind = mtwn_segmentCatmullRom;
    CHECK(mtwnMakeTrack(keys, 3, &def, NULL, mixes, &track) == mtwn_errorInvalid,
          "no color splines");
    // The last keyframe starts no segment: its kind is not read.
    keys[0].kind = mtwn_segmentLinear;
    keys[2].kind = mtwn_segmentCatmullRom;
    CHECK(mtwnMakeTrack(keys, 3, &def, NULL, mixes, &track) == mtwn_success,
          "a last keyframe's kind not read");
    // Keyframes 1e-300 apart jump, as at one offset: extended before them
    // by their width, the mix's progress would be -1.5e300, a NaN color.
    mtwnKeyframe close[3] = {Key(0.0, (mtwnVec4){0, 0, 0, 0.5f}, mtwn_segmentLinear),
                             Key(1e-300, (mtwnVec4){0, 0, 0, 0}, mtwn_segmentLinear),
                             Key(1.0, (mtwnVec4){0.5f, 0.5f, 0.2f, 0.3f}, mtwn_segmentLinear)};
    def.colorSpace = mtwn_colorOklch;
    CHECK(mtwnMakeTrack(close, 3, &def, NULL, mixes, &track) == mtwn_success,
          "keyframes 1e-300 apart");
    CHECK(Same(SampleTrack(&track, -1.5), close[1].value) &&
              Same(SampleTrack(&track, -0.25), close[1].value),
          "before them, the second, as a jump");
}

static mtwnVec4 About(double x, double y, double z, double angle)
{
    double s = sin(angle / 2.0);
    return (mtwnVec4){(float)(x * s), (float)(y * s), (float)(z * s), (float)cos(angle / 2.0)};
}

// A color track eased far before its first keyframe, by back in with an
// overshoot of 1e300 (-1.48e299 at 0.66), is held below black in every
// space: Oklab and OkLCh held it at the largest positive float, brighter
// than white.
static void TestColorFarBefore(void)
{
    mtwnEasing back;
    CHECK(mtwnMakeBackEasing(mtwn_easeIn, 1e300, &back) == mtwn_success, "back, 1e300");
    mtwnKeyframe keys[2] = {Key(0.0, (mtwnVec4){0, 0, 0, 1}, mtwn_segmentLinear),
                            Key(1.0, (mtwnVec4){1, 1, 1, 1}, mtwn_segmentLinear)};
    keys[0].easing = back;
    const mtwnColorSpace spaces[4] = {mtwn_colorSrgb, mtwn_colorLinearSrgb, mtwn_colorOklab,
                                      mtwn_colorOklch};
    mtwnVec4 below = {-0x1.fffffep127f, -0x1.fffffep127f, -0x1.fffffep127f, 1.0f};
    for (int s = 0; s < 4; ++s)
    {
        mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueColor);
        def.colorSpace = spaces[s];
        mtwnSegmentMix mixes[1];
        mtwnTrack track;
        CHECK(mtwnMakeTrack(keys, 2, &def, NULL, mixes, &track) == mtwn_success, "a color track");
        CHECK(Same(SampleTrack(&track, 0.66), below), "held below black");
    }
}

static void TestRotations(void)
{
    mtwnVec4 a = About(0, 0, 1, 0.0);
    mtwnVec4 b = About(0, 0, 1, 1.0);
    mtwnVec4 c = About(0, 1, 0, 2.0);
    mtwnVec4 negatedB = {-b.x, -b.y, -b.z, -b.w};
    mtwnKeyframe keys[3] = {Key(0.0, a, mtwn_segmentLinear), Key(0.5, negatedB, mtwn_segmentStep),
                            Key(1.0, c, mtwn_segmentLinear)};
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueRotation);
    mtwnSegmentMix mixes[2];
    mtwnTrack track;
    CHECK(mtwnMakeTrack(keys, 3, &def, NULL, mixes, &track) == mtwn_success, "a rotation track");
    CHECK(Same(keys[1].value, b), "flipped into the hemisphere of the one before");
    mtwnRotationMix turn;
    CHECK(mtwnMakeRotationMix((mtwnQuat){a.x, a.y, a.z, a.w}, (mtwnQuat){b.x, b.y, b.z, b.w},
                              mtwn_rotationShortest, &turn) == mtwn_success,
          "a mix");
    mtwnQuat q = MixRotation(&turn, 0.4);
    mtwnVec4 got = SampleTrack(&track, 0.2);
    CHECK(got.x == q.x && got.y == q.y && got.z == q.z && got.w == q.w, "slerp per segment");
    CHECK(Same(SampleTrack(&track, 0.7), b), "a step holds");
    // Catmull-Rom per component, normalized: glTF's cubic spline.
    mtwnKeyframe spline[4] = {
        Key(0.0, a, mtwn_segmentCatmullRom), Key(0.3, b, mtwn_segmentCatmullRom),
        Key(0.6, c, mtwn_segmentCatmullRom), Key(1.0, About(1, 0, 0, 0.5), mtwn_segmentCatmullRom)};
    mtwnSegmentMix splineMixes[3];
    CHECK(mtwnMakeTrack(spline, 4, &def, NULL, splineMixes, &track) == mtwn_success, "a spline");
    mtwnPath path;
    CHECK(mtwnMakePath(spline, 4, 4, 0.5, NULL, &path) == mtwn_success, "its components");
    double worst = 0.0;
    double unit = 0.0;
    for (int k = 0; k <= 100; ++k)
    {
        double v[4];
        SamplePath(&path, k / 100.0, v, NULL);
        double norm = sqrt(v[0] * v[0] + v[1] * v[1] + v[2] * v[2] + v[3] * v[3]);
        mtwnVec4 r = SampleTrack(&track, k / 100.0);
        double e = fabs((double)r.x - v[0] / norm) + fabs((double)r.y - v[1] / norm) +
                   fabs((double)r.z - v[2] / norm) + fabs((double)r.w - v[3] / norm);
        worst = e > worst ? e : worst;
        double length = sqrt((double)(r.x * r.x + r.y * r.y + r.z * r.z + r.w * r.w));
        unit = fabs(length - 1.0) > unit ? fabs(length - 1.0) : unit;
    }
    CHECK(worst <= 2e-7 && unit <= 2e-7, "the component path normalized, of unit length");
    // Unnormalized keyframes come out unit too.
    mtwnKeyframe big[2] = {Key(0.0, (mtwnVec4){0, 0, 0, 2}, mtwn_segmentStep),
                           Key(1.0, (mtwnVec4){0, 0, 3, 0}, mtwn_segmentLinear)};
    mtwnSegmentMix bigMixes[1];
    CHECK(mtwnMakeTrack(big, 2, &def, NULL, bigMixes, &track) == mtwn_success &&
              SampleTrack(&track, 0.5).w == 1.0f && SampleTrack(&track, 1.0).z == 1.0f,
          "a step's rotations normalized");
    // Bezier controls flip with their keyframe; the longest path flips
    // nothing, and takes equal rotations on a spline, which no slerp uses.
    mtwnKeyframe curved[2] = {Key(0.0, a, mtwn_segmentBezier),
                              Key(1.0, negatedB, mtwn_segmentLinear)};
    curved[0].out = a;
    curved[1].in = negatedB;
    mtwnSegmentMix curvedMixes[1];
    def = mtwnDefaultTrackDef(mtwn_valueRotation);
    CHECK(mtwnMakeTrack(curved, 2, &def, NULL, curvedMixes, &track) == mtwn_success &&
              Same(curved[1].value, b) && Same(curved[1].in, b),
          "a Bezier rotation's controls flip with it");
    mtwnKeyframe far[2] = {Key(0.0, a, mtwn_segmentCatmullRom),
                           Key(1.0, negatedB, mtwn_segmentLinear)};
    def.rotationPath = mtwn_rotationLongest;
    CHECK(mtwnMakeTrack(far, 2, &def, NULL, curvedMixes, &track) == mtwn_success &&
              Same(far[1].value, negatedB),
          "the longest path flips nothing");
    mtwnKeyframe equal[2] = {Key(0.0, a, mtwn_segmentCatmullRom), Key(1.0, a, mtwn_segmentLinear)};
    CHECK(mtwnMakeTrack(equal, 2, &def, NULL, curvedMixes, &track) == mtwn_success,
          "equal rotations the long way on a spline, which turns no slerp");
    mtwnKeyframe longLine[2] = {Key(0.0, a, mtwn_segmentLinear), Key(1.0, b, mtwn_segmentLinear)};
    CHECK(mtwnMakeTrack(longLine, 2, &def, NULL, curvedMixes, &track) == mtwn_success,
          "distinct rotations the long way on a line, its slerp made");
    // An easing at 1 inside a spline segment: the end keyframe, normalized.
    mtwnVec4 odd = {0.1f, -0.7f, 0.3f, 0.6f};
    mtwnKeyframe early[3] = {Key(0.0, a, mtwn_segmentCatmullRom), Key(0.5, odd, mtwn_segmentLinear),
                             Key(1.0, c, mtwn_segmentLinear)};
    CHECK(mtwnMakeStepsEasing(1, mtwn_jumpStart, &early[0].easing) == mtwn_success,
          "steps(1, start)");
    def = mtwnDefaultTrackDef(mtwn_valueRotation);
    mtwnSegmentMix earlyMixes[2];
    CHECK(mtwnMakeTrack(early, 3, &def, NULL, earlyMixes, &track) == mtwn_success, "made");
    double ox = (double)odd.x;
    double oy = (double)odd.y;
    double oz = (double)odd.z;
    double ow = (double)odd.w;
    double n = sqrt(ox * ox + oy * oy + oz * oz + ow * ow);
    mtwnVec4 end = SampleTrack(&track, 0.25);
    CHECK(end.x == (float)((double)odd.x / n) && end.y == (float)((double)odd.y / n) &&
              end.z == (float)((double)odd.z / n) && end.w == (float)((double)odd.w / n),
          "exactly the end keyframe normalized");
    // A refused track leaves its keyframes as they were.
    mtwnKeyframe still[2] = {Key(0.0, a, mtwn_segmentLinear), Key(1.0, a, mtwn_segmentLinear)};
    def.rotationPath = mtwn_rotationLongest;
    CHECK(mtwnMakeTrack(still, 2, &def, NULL, mixes, &track) == mtwn_errorInvalid,
          "the long way between equal rotations");
    mtwnKeyframe zero[2] = {Key(0.0, a, mtwn_segmentLinear),
                            Key(1.0, (mtwnVec4){0, 0, 0, 0}, mtwn_segmentLinear)};
    def.rotationPath = mtwn_rotationShortest;
    CHECK(mtwnMakeTrack(zero, 2, &def, NULL, mixes, &track) == mtwn_errorInvalid,
          "a zero rotation");
}

// A rotation track refuses an all-zero keyframe and takes others, one of
// four nonzero channels and a half turn about each axis.
static void TestRotationZero(void)
{
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueRotation);
    mtwnSegmentMix mixes[1];
    mtwnTrack track;
    mtwnKeyframe zero[2] = {Key(0.0, (mtwnVec4){0, 0, 0, 0}, mtwn_segmentLinear),
                            Key(1.0, (mtwnVec4){0, 0, 0, 1}, mtwn_segmentLinear)};
    CHECK(mtwnMakeTrack(zero, 2, &def, NULL, mixes, &track) == mtwn_errorInvalid,
          "an all-zero rotation refused");
    // Starting a curve too, which makes no mix to refuse it.
    zero[0].kind = mtwn_segmentCatmullRom;
    CHECK(mtwnMakeTrack(zero, 2, &def, NULL, mixes, &track) == mtwn_errorInvalid,
          "an all-zero rotation on a curve refused");
    mtwnKeyframe full[2] = {Key(0.0, (mtwnVec4){0.5f, 0.5f, 0.5f, 0.5f}, mtwn_segmentLinear),
                            Key(1.0, (mtwnVec4){0, 0, 0, 1}, mtwn_segmentLinear)};
    CHECK(mtwnMakeTrack(full, 2, &def, NULL, mixes, &track) == mtwn_success,
          "a rotation of four nonzero channels taken");
    mtwnKeyframe half[2] = {Key(0.0, (mtwnVec4){1, 0, 0, 0}, mtwn_segmentLinear),
                            Key(1.0, (mtwnVec4){0, 0, 0, 1}, mtwn_segmentLinear)};
    CHECK(mtwnMakeTrack(half, 2, &def, NULL, mixes, &track) == mtwn_success,
          "a half turn about x taken");
    mtwnVec4 quarter = SampleTrack(&track, 0.5);
    CHECK(fabs((double)quarter.x - sqrt(0.5)) <= 1e-6 && quarter.y == 0.0f && quarter.z == 0.0f &&
              fabs((double)quarter.w - sqrt(0.5)) <= 1e-6,
          "from it, a quarter turn about x half way, no snap");
    // Each channel alone is a rotation: a half turn about y, then about z.
    const mtwnVec4 alone[2] = {{0, 1, 0, 0}, {0, 0, 1, 0}};
    for (int i = 0; i < 2; ++i)
    {
        mtwnKeyframe one[2] = {Key(0.0, alone[i], mtwn_segmentLinear),
                               Key(1.0, (mtwnVec4){0, 0, 0, 1}, mtwn_segmentLinear)};
        CHECK(mtwnMakeTrack(one, 2, &def, NULL, mixes, &track) == mtwn_success,
              "a half turn about y or z taken");
    }
}

// A curved rotation extrapolated so far its cubic overflows: still a unit
// rotation, along the overflowing components, not NaN.
static void TestRotationFarOut(void)
{
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueRotation);
    mtwnSegmentMix mixes[2];
    mtwnTrack track;
    mtwnKeyframe keys[3] = {Key(0.0, (mtwnVec4){0, -0.64f, 0, 1}, mtwn_segmentCatmullRom),
                            Key(1e-300, (mtwnVec4){0, 0, 0, 1}, mtwn_segmentCatmullRom),
                            Key(1.0, (mtwnVec4){0, 0.3f, 0, 1}, mtwn_segmentCatmullRom)};
    CHECK(mtwnMakeTrack(keys, 3, &def, NULL, mixes, &track) == mtwn_success, "made");
    bool unit = true;
    for (double progress = -1.5; progress < 3.0; progress += 0.5)
    {
        mtwnVec4 q = SampleTrack(&track, progress);
        double norm = sqrt((double)q.x * (double)q.x + (double)q.y * (double)q.y +
                           (double)q.z * (double)q.z + (double)q.w * (double)q.w);
        unit = unit && fabs(norm - 1.0) < 1e-6;
    }
    CHECK(unit, "unit before, within and after its segments");
    // A segment of width 1 extended: a Catmull-Rom of two keyframes, its
    // cubic of degree 1, to -1e200 (the components finite, their squares
    // not), and a Bezier of degree 3 to -1e120 (its components past the
    // doubles). Unit still, the largest components ruling.
    mtwnKeyframe wide[2] = {Key(0.0, (mtwnVec4){0, -0.64f, 0, 1}, mtwn_segmentCatmullRom),
                            Key(1.0, (mtwnVec4){0, 0.3f, 0, 1}, mtwn_segmentCatmullRom)};
    mtwnKeyframe curved[2] = {Key(0.0, (mtwnVec4){0, 0, 0, 1}, mtwn_segmentBezier),
                              Key(1.0, (mtwnVec4){0, 0.3f, 0, 1}, mtwn_segmentLinear)};
    curved[0].out = (mtwnVec4){0, 2.0f, 0, 1};
    curved[1].in = (mtwnVec4){0, -2.0f, 0, 1};
    for (int far = 0; far < 2; ++far)
    {
        CHECK(mtwnMakeTrack(far == 0 ? wide : curved, 2, &def, NULL, mixes, &track) == mtwn_success,
              "made");
        mtwnVec4 q = SampleTrack(&track, far == 0 ? -1e200 : -1e120);
        double norm = sqrt((double)q.x * (double)q.x + (double)q.y * (double)q.y +
                           (double)q.z * (double)q.z + (double)q.w * (double)q.w);
        CHECK(fabs(norm - 1.0) < 1e-6,
              far == 0 ? "unit where the squares overflow" : "unit where the components do");
    }
    // There y's cubic reaches -infinity and w holds 1: the turn is y's
    // alone, not the segment's start.
    mtwnVec4 overflowed = SampleTrack(&track, -1e120);
    CHECK(overflowed.x == 0.0f && overflowed.y == -1.0f && overflowed.z == 0.0f &&
              overflowed.w == 0.0f,
          "along the overflowing component");
    // The longest way, a Bezier whose w crosses 0 at half way with x, y
    // and z 0: the cubic cancels to nothing, and the segment's start
    // stands in.
    def.rotationPath = mtwn_rotationLongest;
    mtwnKeyframe through[2] = {Key(0.0, (mtwnVec4){0, 0, 0, 1}, mtwn_segmentBezier),
                               Key(1.0, (mtwnVec4){0, 0, 0, -1}, mtwn_segmentLinear)};
    through[0].out = (mtwnVec4){0, 0, 0, 0.5f};
    through[1].in = (mtwnVec4){0, 0, 0, -0.5f};
    CHECK(mtwnMakeTrack(through, 2, &def, NULL, mixes, &track) == mtwn_success, "made");
    mtwnVec4 half = SampleTrack(&track, 0.5);
    CHECK(half.x == 0.0f && half.y == 0.0f && half.z == 0.0f && half.w == 1.0f,
          "cancelled to nothing: the segment's start");
}

static void TestRefusals(void)
{
    float deg = (float)(s_pi / 180.0);
    mtwnKeyframe keys[2] = {Key(0.0, (mtwnVec4){350 * deg, 0, 0, 0}, mtwn_segmentLinear),
                            Key(1.0, (mtwnVec4){10 * deg, 0, 0, 0}, mtwn_segmentLinear)};
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueAngle);
    mtwnTrack track;
    def.alpha = 2.0;
    CHECK(mtwnMakeTrack(keys, 2, &def, NULL, NULL, &track) == mtwn_errorInvalid &&
              keys[1].value.x == 10 * deg,
          "refused, and the keyframes not unwrapped");
    def = mtwnDefaultTrackDef(10);
    CHECK(mtwnMakeTrack(keys, 2, &def, NULL, NULL, &track) == mtwn_errorInvalid, "a kind");
    def = mtwnDefaultTrackDef(mtwn_valueRotation);
    def.rotationPath = 2;
    mtwnSegmentMix mixes[1];
    CHECK(mtwnMakeTrack(keys, 2, &def, NULL, mixes, &track) == mtwn_errorInvalid, "a path");
    keys[0].kind = mtwn_segmentStep;
    CHECK(mtwnMakeTrack(keys, 2, &def, NULL, mixes, &track) == mtwn_errorInvalid,
          "a path, though only steps, which make no mix");
    keys[0].kind = mtwn_segmentLinear;
    def = mtwnDefaultTrackDef(mtwn_valueScalar);
    CHECK(mtwnMakeTrack(keys, 2, NULL, NULL, NULL, &track) == mtwn_errorInvalid, "no def");
    CHECK(mtwnMakeTrack(keys, 2, &def, NULL, NULL, NULL) == mtwn_errorInvalid, "no out");
    def = mtwnDefaultTrackDef(mtwn_valueDiscrete);
    double lengths[2];
    CHECK(mtwnMakeTrack(keys, 2, &def, lengths, NULL, &track) == mtwn_errorInvalid,
          "no constant speed for discrete values");
}

// Whether a track's sample refuses it at a progress, leaving its out as
// it was.
static bool TrackRefused(const mtwnTrack* track, double progress)
{
    mtwnVec4 value = {7.0f, 7.0f, 7.0f, 7.0f};
    return mtwnSampleTrack(track, progress, &value) == mtwn_errorInvalid &&
           Same(value, (mtwnVec4){7.0f, 7.0f, 7.0f, 7.0f});
}

static bool TrackTaken(const mtwnTrack* track, double progress)
{
    mtwnVec4 value;
    return mtwnSampleTrack(track, progress, &value) == mtwn_success;
}

// A sample refuses a track whose fields, or whose path's, no maker gives,
// each on its own, a progress not finite, and the segment it reads as a
// path's sample refuses it.
static void TestSampleRefusals(void)
{
    mtwnKeyframe keys[3] = {Key(0.0, (mtwnVec4){1, 0, 0, 0}, mtwn_segmentLinear),
                            Key(0.5, (mtwnVec4){2, 0, 0, 0}, mtwn_segmentLinear),
                            Key(1.0, (mtwnVec4){4, 0, 0, 0}, mtwn_segmentLinear)};
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueScalar);
    mtwnTrack made;
    double lengths[3];
    CHECK(mtwnMakeTrack(keys, 3, &def, lengths, NULL, &made) == mtwn_success, "a number track");
    CHECK(TrackTaken(&made, 0.25), "as made");
    mtwnVec4 value;
    CHECK(mtwnSampleTrack(NULL, 0.5, &value) == mtwn_errorInvalid &&
              mtwnSampleTrack(&made, 0.5, NULL) == mtwn_errorInvalid,
          "a null track or out");
    CHECK(TrackRefused(&made, (double)NAN) && TrackRefused(&made, (double)INFINITY),
          "a progress not finite");
    mtwnTrack track = made;
    track.kind = mtwn_valueScale + 1;
    CHECK(TrackRefused(&track, 0.5), "an unknown kind");
    track = made;
    track.path.alpha = 2.0;
    CHECK(TrackRefused(&track, 0.5), "its path's fields");
    track = made;
    track.kind = mtwn_valueVec2;
    CHECK(TrackRefused(&track, 0.5), "channels not its kind's");
    track = made;
    track.path.logarithmic = 1;
    CHECK(TrackRefused(&track, 0.5), "logarithmic, not a scale");
    mtwnSegmentMix mixes[2];
    track = made;
    track.mixes = mixes;
    CHECK(TrackRefused(&track, 0.5), "mixes for numbers");
    keys[1].kind = mtwn_segmentMonotone + 1;
    CHECK(TrackRefused(&made, 0.75) && TrackTaken(&made, 0.25), "the segment read, not another");
    keys[1].kind = mtwn_segmentLinear;

    def = mtwnDefaultTrackDef(mtwn_valueScale);
    CHECK(mtwnMakeTrack(keys, 3, &def, lengths, NULL, &made) == mtwn_success, "a scale track");
    track = made;
    track.path.logarithmic = 0;
    CHECK(TrackRefused(&track, 0.5), "a scale's path not logarithmic");
    CHECK(TrackTaken(&made, 0.5), "as made");

    def = mtwnDefaultTrackDef(mtwn_valueColor);
    mtwnKeyframe colors[2] = {Key(0.0, (mtwnVec4){1, 0, 0, 1}, mtwn_segmentLinear),
                              Key(1.0, (mtwnVec4){0, 0, 1, 1}, mtwn_segmentLinear)};
    CHECK(mtwnMakeTrack(colors, 2, &def, NULL, mixes, &made) == mtwn_success, "a color track");
    track = made;
    track.mixes = NULL;
    CHECK(TrackRefused(&track, 0.5), "a color track without its mixes");
    track = made;
    track.path.lengths = lengths;
    CHECK(TrackRefused(&track, 0.5), "a color track at constant speed");
    colors[0].easing.mode = 4;
    CHECK(TrackRefused(&made, 0.5), "an easing no maker gives where read");
    colors[0].easing = mtwnMakeLinearEasing();
    CHECK(TrackTaken(&made, 0.5), "as made again");
}

static mtwnVec4 Scale(float s)
{
    return (mtwnVec4){s, 0, 0, 0};
}

// Scales: a track moves their logarithms, so equal
// steps of progress multiply by equal ratios.
static void TestScales(void)
{
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueScale);
    mtwnTrack track;
    mtwnKeyframe linear[3] = {Key(0.0, Scale(1.0f), mtwn_segmentLinear),
                              Key(0.5, Scale(100.0f), mtwn_segmentLinear),
                              Key(1.0, Scale(10000.0f), mtwn_segmentLinear)};
    CHECK(mtwnMakeTrack(linear, 3, &def, NULL, NULL, &track) == mtwn_success, "a scale track");
    CHECK(SampleTrack(&track, 0.0).x == 1.0f && SampleTrack(&track, 0.5).x == 100.0f &&
              SampleTrack(&track, 1.0).x == 10000.0f,
          "its keyframes exactly");
    double worst = 0.0;
    for (int k = 0; k <= 16; ++k)
    {
        double want = pow(10.0, 4.0 * k / 16.0);
        worst = fmax(worst, fabs((double)SampleTrack(&track, k / 16.0).x - want) / want);
    }
    CHECK(worst <= 1e-6, "linear segments geometric: a decade each eighth");
    // Uniform Catmull-Rom through equally spaced decades is linear in
    // the logarithm, so 10^(3p).
    mtwnKeyframe curve[4] = {Key(0.0, Scale(1.0f), mtwn_segmentCatmullRom),
                             Key(1.0 / 3.0, Scale(10.0f), mtwn_segmentCatmullRom),
                             Key(2.0 / 3.0, Scale(100.0f), mtwn_segmentCatmullRom),
                             Key(1.0, Scale(1000.0f), mtwn_segmentCatmullRom)};
    def.alpha = 0.0;
    CHECK(mtwnMakeTrack(curve, 4, &def, NULL, NULL, &track) == mtwn_success, "a curved one");
    worst = 0.0;
    for (int k = 0; k <= 30; ++k)
    {
        double want = pow(10.0, 3.0 * k / 30.0);
        worst = fmax(worst, fabs((double)SampleTrack(&track, k / 30.0).x - want) / want);
    }
    CHECK(worst <= 1e-6, "Catmull-Rom in the logarithm");
    // At constant speed the logarithm's length: 1 to 10 is one decade of
    // three, wherever its keyframe's offset says.
    mtwnKeyframe uneven[3] = {Key(0.0, Scale(1.0f), mtwn_segmentLinear),
                              Key(0.9, Scale(10.0f), mtwn_segmentLinear),
                              Key(1.0, Scale(1000.0f), mtwn_segmentLinear)};
    double lengths[3];
    def.alpha = 0.5;
    CHECK(mtwnMakeTrack(uneven, 3, &def, lengths, NULL, &track) == mtwn_success,
          "at constant speed");
    CHECK(fabs(lengths[2] - 3.0 * log(10.0)) <= 1e-12, "its length three decades in the logarithm");
    CHECK(fabsf(SampleTrack(&track, 1.0 / 3.0).x - 10.0f) <= 1e-5f, "a third of the way is 10");
    // A step holds; a Bezier's controls are scales too.
    mtwnKeyframe held[2] = {Key(0.0, Scale(2.0f), mtwn_segmentStep),
                            Key(1.0, Scale(8.0f), mtwn_segmentLinear)};
    CHECK(mtwnMakeTrack(held, 2, &def, NULL, NULL, &track) == mtwn_success &&
              SampleTrack(&track, 0.7).x == 2.0f && SampleTrack(&track, 1.0).x == 8.0f,
          "a step holds");
    mtwnKeyframe bezier[2] = {Key(0.0, Scale(1.0f), mtwn_segmentBezier),
                              Key(1.0, Scale(16.0f), mtwn_segmentLinear)};
    bezier[0].out = Scale(2.0f);
    bezier[1].in = Scale(8.0f);
    CHECK(mtwnMakeTrack(bezier, 2, &def, NULL, NULL, &track) == mtwn_success &&
              fabsf(SampleTrack(&track, 0.5).x - 4.0f) <= 1e-5f,
          "1, 2, 8, 16 are 2^0, 2^1, 2^3, 2^4: halfway is 2^2");
    // A quarter of the way the cubic in the logarithm, 0, 1, 3, 4, is
    // 0.90625: not the line's 2^1.
    CHECK(fabs((double)SampleTrack(&track, 0.25).x - pow(2.0, 0.90625)) <= 1e-5,
          "a quarter of the way along its curve, not its line");
    // The last keyframe starts no segment: a Bezier kind there, its out
    // handle left 0, is not read as a control.
    mtwnKeyframe last[2] = {Key(0.0, Scale(1.0f), mtwn_segmentLinear),
                            Key(1.0, Scale(16.0f), mtwn_segmentBezier)};
    CHECK(mtwnMakeTrack(last, 2, &def, NULL, NULL, &track) == mtwn_success,
          "a last keyframe's out handle not read");
    // Extended far past its ends, a scale stays a positive float where
    // its logarithm's line leaves a float's range.
    def.alpha = 0.0;
    mtwnKeyframe falls[3] = {Key(0.0, Scale(1000.0f), mtwn_segmentLinear),
                             Key(0.01, Scale(1.0f), mtwn_segmentLinear),
                             Key(1.0, Scale(1.0f), mtwn_segmentLinear)};
    CHECK(mtwnMakeTrack(falls, 3, &def, NULL, NULL, &track) == mtwn_success, "a steep fall");
    CHECK(SampleTrack(&track, -1.5).x == 0x1.fffffep127f, "before it, the largest float");
    falls[0].value = Scale(0.001f);
    CHECK(mtwnMakeTrack(falls, 3, &def, NULL, NULL, &track) == mtwn_success, "a steep rise");
    CHECK(SampleTrack(&track, -1.5).x == 0x1p-149f, "before it, the smallest");
    mtwnKeyframe far[3] = {Key(0.0, Scale(53.7f), mtwn_segmentCatmullRom),
                           Key(0.0196, Scale(1.96f), mtwn_segmentCatmullRom),
                           Key(1.0, Scale(53.7f), mtwn_segmentLinear)};
    CHECK(mtwnMakeTrack(far, 3, &def, NULL, NULL, &track) == mtwn_success, "a curved one");
    float before = SampleTrack(&track, -1.5).x;
    CHECK(before > 0.0f && isfinite(before), "the fuzzer's: never infinite or 0");
    bezier[1].in = Scale(0.0f);
    CHECK(mtwnMakeTrack(bezier, 2, &def, NULL, NULL, &track) == mtwn_errorInvalid,
          "a control of 0 refused");
    bezier[1].in = Scale(8.0f);
    bezier[0].out = Scale(0.0f);
    CHECK(mtwnMakeTrack(bezier, 2, &def, NULL, NULL, &track) == mtwn_errorInvalid,
          "an out control of 0 refused");
    linear[1].value = Scale(-1.0f);
    CHECK(mtwnMakeTrack(linear, 3, &def, NULL, NULL, &track) == mtwn_errorInvalid,
          "a value below 0 refused");
}

// The shortest path flips a rotation into the hemisphere of the one
// before by their 4D dot product, every channel counted: (0, 0.8, 0, 0.6)
// to (0, 0.8, 0, -0.6) is 0.64 - 0.36 above 0, so no flip.
static void TestRotationHemisphere(void)
{
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueRotation);
    mtwnSegmentMix mixes[1];
    mtwnTrack track;
    // About each axis in turn, its channel 0.8 and w 0.6.
    for (int axis = 0; axis < 3; ++axis)
    {
        float c[3] = {0, 0, 0};
        c[axis] = 0.8f;
        mtwnKeyframe keys[2] = {Key(0.0, (mtwnVec4){c[0], c[1], c[2], 0.6f}, mtwn_segmentLinear),
                                Key(1.0, (mtwnVec4){c[0], c[1], c[2], -0.6f}, mtwn_segmentLinear)};
        CHECK(mtwnMakeTrack(keys, 2, &def, NULL, mixes, &track) == mtwn_success &&
                  Same(keys[1].value, (mtwnVec4){c[0], c[1], c[2], -0.6f}),
              "not flipped: its dot is above 0");
        keys[1].value = (mtwnVec4){-c[0], -c[1], -c[2], 0.6f};
        CHECK(mtwnMakeTrack(keys, 2, &def, NULL, mixes, &track) == mtwn_success &&
                  Same(keys[1].value, (mtwnVec4){c[0], c[1], c[2], -0.6f}),
              "flipped: its dot is below 0");
    }
}

static void TestAnglesFarOut(void)
{
    // From -3e38 the shorter way to 3e38 unwraps it to about -3e38: its
    // control on it moves the 6e38 with it, a shift no float holds, to
    // the value's own float.
    mtwnKeyframe keys[2] = {Key(0.0, (mtwnVec4){-3e38f, 0, 0, 0}, mtwn_segmentBezier),
                            Key(1.0, (mtwnVec4){3e38f, 0, 0, 0}, mtwn_segmentLinear)};
    keys[0].out = (mtwnVec4){-3e38f, 0, 0, 0};
    keys[1].in = (mtwnVec4){3e38f, 0, 0, 0};
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueAngle);
    mtwnTrack track;
    bool made = mtwnMakeTrack(keys, 2, &def, NULL, NULL, &track) == mtwn_success;
    CHECK(made, "unwrapped by 6e38: made");
    CHECK(fabs((double)keys[1].value.x + 3e38) <= 0x1p104 && keys[1].in.x == keys[1].value.x,
          "the control on its keyframe moved with it");
    mtwnVec4 half = made ? SampleTrack(&track, 0.5) : (mtwnVec4){0};
    CHECK(fabs((double)half.x + 3e38) <= 0x1p104, "and the segment between them");
    // A control 6e38 below its keyframe at 3e38, unwrapped to about 0:
    // past the floats, held at the lowest.
    mtwnKeyframe far[2] = {Key(0.0, (mtwnVec4){0, 0, 0, 0}, mtwn_segmentBezier),
                           Key(1.0, (mtwnVec4){3e38f, 0, 0, 0}, mtwn_segmentLinear)};
    far[1].in = (mtwnVec4){-3e38f, 0, 0, 0};
    made = mtwnMakeTrack(far, 2, &def, NULL, NULL, &track) == mtwn_success;
    CHECK(made && fabsf(far[1].value.x) <= 8.0f && far[1].in.x == -0x1.fffffep127f,
          "a control moved past the floats: made, held at the lowest");
    half = made ? SampleTrack(&track, 0.5) : (mtwnVec4){0};
    CHECK(isfinite(half.x) && half.x < -1e37f, "its segment drawn toward it");
}

// A track's mixes are the host's, as its keyframes are: a sample checks the
// mix of the segment it reads, a color's unless the segment steps and a
// rotation's where it is linear, and no other.
static void TestMixChecks(void)
{
    mtwnKeyframe colors[3] = {Key(0.0, (mtwnVec4){1, 0, 0, 1}, mtwn_segmentLinear),
                              Key(0.5, (mtwnVec4){0, 0, 1, 1}, mtwn_segmentStep),
                              Key(1.0, (mtwnVec4){0, 1, 0, 0.5f}, mtwn_segmentLinear)};
    mtwnTrackDef def = mtwnDefaultTrackDef(mtwn_valueColor);
    mtwnSegmentMix mixes[2];
    mtwnTrack track;
    CHECK(mtwnMakeTrack(colors, 3, &def, NULL, mixes, &track) == mtwn_success, "a color track");
    mixes[0].color.space = 9;
    mixes[1].color.space = 9;
    mtwnVec4 v = {0};
    CHECK(TrackRefused(&track, 0.25) && mtwnSampleTrack(&track, 0.75, &v) == mtwn_success,
          "a forged color mix refused where it is read, not where a step holds");

    mtwnVec4 a = About(0, 0, 1, 0.0);
    mtwnVec4 b = About(0, 0, 1, 1.0);
    mtwnVec4 c = About(0, 1, 0, 2.0);
    mtwnKeyframe turns[4] = {Key(0.0, a, mtwn_segmentLinear), Key(0.3, b, mtwn_segmentStep),
                             Key(0.6, c, mtwn_segmentCatmullRom), Key(1.0, a, mtwn_segmentLinear)};
    def = mtwnDefaultTrackDef(mtwn_valueRotation);
    mtwnSegmentMix spins[3];
    CHECK(mtwnMakeTrack(turns, 4, &def, NULL, spins, &track) == mtwn_success, "a rotation track");
    for (int i = 0; i < 3; ++i)
    {
        spins[i].rotation.angle = -1.0;
    }
    CHECK(TrackRefused(&track, 0.1) && mtwnSampleTrack(&track, 0.45, &v) == mtwn_success &&
              mtwnSampleTrack(&track, 0.8, &v) == mtwn_success,
          "a forged rotation mix refused where it is read, not where a step or a spline is");
}

int main(void)
{
    TestRotationZero();
    TestRotationFarOut();
    TestNumbers();
    TestKeyframeOffsets();
    TestSamplePastFloats();
    TestHostInfinity();
    TestDiscrete();
    TestAngles();
    TestRotationHemisphere();
    TestAnglesFarOut();
    TestColors();
    TestColorFarBefore();
    TestRotations();
    TestRefusals();
    TestSampleRefusals();
    TestScales();
    TestMixChecks();
    return s_failures == 0 ? 0 : 1;
}
