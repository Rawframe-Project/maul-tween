// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Staggers: items one cell apart are each apart in a
// row and in a grid, the nearest items begin at the start, every origin
// and axis measures what it names, a random order is a permutation that
// repeats for its seed with the same bits everywhere, and misuse writes
// nothing.

#include "stagger_internal.h"
#include "test_harness.h"

#include "maul-tween/context.h"
#include "maul-tween/easing.h"
#include "maul-tween/target.h"
#include "maul-tween/timing.h"
#include "maul-tween/transition.h"

#include <math.h>
#include <stdint.h>

static bool Near(double a, double b)
{
    return fabs(a - b) <= 1e-15;
}

// Whether count offsets are near the expected ones.
static bool NearAll(const double* got, const double* expected, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
    {
        if (!Near(got[i], expected[i]))
        {
            return false;
        }
    }
    return true;
}

static void TestRow(void)
{
    mtwnStagger stagger = mtwnDefaultStagger();
    double got[5];
    CHECK(mtwnComputeStagger(&stagger, 5, got) == mtwn_success, "the default");
    CHECK(NearAll(got, (const double[]){0.0, 0.1, 0.2, 0.3, 0.4}, 5), "each between neighbors");
    CHECK(got[0] == 0.0, "the first at the start");
    double last[5];
    stagger.origin = mtwn_staggerLast;
    CHECK(mtwnComputeStagger(&stagger, 5, last) == mtwn_success, "from the last");
    bool reversed = true;
    for (int i = 0; i < 5; ++i)
    {
        reversed = reversed && last[i] == got[4 - i];
    }
    CHECK(reversed, "the last reverses the first");
    stagger.origin = mtwn_staggerCenter;
    CHECK(mtwnComputeStagger(&stagger, 5, got) == mtwn_success &&
              NearAll(got, (const double[]){0.2, 0.1, 0.0, 0.1, 0.2}, 5),
          "from the center of an odd count");
    CHECK(mtwnComputeStagger(&stagger, 4, got) == mtwn_success &&
              NearAll(got, (const double[]){0.1, 0.0, 0.0, 0.1}, 4),
          "from the center of an even count, the nearest at the start");
    stagger.origin = mtwn_staggerEdges;
    CHECK(mtwnComputeStagger(&stagger, 5, got) == mtwn_success &&
              NearAll(got, (const double[]){0.0, 0.1, 0.2, 0.1, 0.0}, 5),
          "from the edges");
    stagger.origin = mtwn_staggerIndex;
    stagger.index = 1;
    CHECK(mtwnComputeStagger(&stagger, 5, got) == mtwn_success &&
              NearAll(got, (const double[]){0.1, 0.0, 0.1, 0.2, 0.3}, 5),
          "from an index");
    stagger.origin = mtwn_staggerFirst;
    stagger.columns = 9;
    CHECK(mtwnComputeStagger(&stagger, 5, got) == mtwn_success &&
              NearAll(got, (const double[]){0.0, 0.1, 0.2, 0.3, 0.4}, 5),
          "more columns than items is one row");
}

static void TestSpacing(void)
{
    mtwnStagger stagger = mtwnDefaultStagger();
    stagger.spacingKind = mtwn_staggerAmount;
    stagger.spacing = 1.0;
    stagger.start = 2.0;
    double got[5];
    CHECK(mtwnComputeStagger(&stagger, 5, got) == mtwn_success && got[0] == 2.0 && got[1] == 2.25 &&
              got[2] == 2.5 && got[3] == 2.75 && got[4] == 3.0,
          "an amount is the whole spread, exactly");
    CHECK(mtwnMakePowerEasing(mtwn_easeIn, 2.0, &stagger.easing) == mtwn_success &&
              mtwnComputeStagger(&stagger, 5, got) == mtwn_success && got[1] == 2.0625 &&
              got[2] == 2.25 && got[4] == 3.0,
          "eased");
    stagger.easing = mtwnMakeLinearEasing();
    stagger.start = 3.0;
    stagger.spacing = -1.0;
    CHECK(mtwnComputeStagger(&stagger, 5, got) == mtwn_success && got[0] == 4.0 && got[4] == 3.0,
          "a negative spread reverses the order, the farthest at the start");
    CHECK(mtwnComputeStagger(&stagger, 1, got) == mtwn_success && got[0] == 4.0,
          "one item the nearest, past the start by the spread");
    stagger.origin = mtwn_staggerEdges;
    CHECK(mtwnComputeStagger(&stagger, 2, got) == mtwn_success && got[0] == 4.0 && got[1] == 4.0,
          "all at the same distance, all the nearest");
    CHECK(mtwnComputeStagger(&stagger, 0, NULL) == mtwn_success, "no items");
}

static void TestGrid(void)
{
    mtwnStagger stagger = mtwnDefaultStagger();
    stagger.columns = 3;
    stagger.origin = mtwn_staggerCenter;
    double got[9];
    CHECK(mtwnComputeStagger(&stagger, 9, got) == mtwn_success, "a 3 by 3 grid");
    CHECK(got[4] == 0.0 && Near(got[1], 0.1) && Near(got[3], 0.1) && Near(got[5], 0.1) &&
              Near(got[7], 0.1),
          "a cell from the center is each from it");
    CHECK(Near(got[0], 0.1 * sqrt(2.0)) && got[0] == got[2] && got[0] == got[6] && got[0] == got[8],
          "the corners at the diagonal");
    stagger.origin = mtwn_staggerEdges;
    CHECK(mtwnComputeStagger(&stagger, 9, got) == mtwn_success && got[4] == 0.1 && got[0] == 0.0 &&
              got[1] == 0.0 && got[3] == 0.0 && got[5] == 0.0 && got[7] == 0.0 && got[8] == 0.0,
          "from the edges of a grid, every border cell first, the center last");
    stagger.columns = 1;
    CHECK(mtwnComputeStagger(&stagger, 5, got) == mtwn_success && got[0] == 0.0 && got[4] == 0.0 &&
              Near(got[1], 0.1) && Near(got[2], 0.2) && Near(got[3], 0.1),
          "from the edges of one column, by its rows");
    stagger.columns = 3;
    stagger.origin = mtwn_staggerFirst;
    stagger.axis = mtwn_staggerX;
    CHECK(mtwnComputeStagger(&stagger, 6, got) == mtwn_success && got[3] == got[0] &&
              got[4] == got[1] && got[5] == got[2] && Near(got[2], 0.2),
          "along the columns only");
    stagger.axis = mtwn_staggerY;
    CHECK(mtwnComputeStagger(&stagger, 6, got) == mtwn_success && got[0] == got[2] &&
              got[3] == got[5] && Near(got[3], 0.1),
          "along the rows only");
    // From the center, so items lie on both sides of the origin.
    stagger.origin = mtwn_staggerCenter;
    stagger.axis = mtwn_staggerX;
    CHECK(mtwnComputeStagger(&stagger, 6, got) == mtwn_success && got[1] == 0.0 &&
              Near(got[0], 0.1) && got[0] == got[2] && got[3] == got[5],
          "along the columns, either side of the center");
    stagger.axis = mtwn_staggerY;
    CHECK(mtwnComputeStagger(&stagger, 9, got) == mtwn_success && got[4] == 0.0 &&
              Near(got[1], 0.1) && got[1] == got[7],
          "along the rows, either side of the center");
    stagger.origin = mtwn_staggerFirst;
    stagger.axis = mtwn_staggerBoth;
    stagger.origin = mtwn_staggerPoint;
    stagger.pointX = 1.0;
    stagger.pointY = 0.0;
    CHECK(mtwnComputeStagger(&stagger, 6, got) == mtwn_success && got[2] == 0.0 &&
              Near(got[1], 0.1) && Near(got[5], 0.1),
          "from a point, the top right");
    // Five items in two columns: the last row holds one, the last item.
    stagger.columns = 2;
    stagger.origin = mtwn_staggerLast;
    CHECK(mtwnComputeStagger(&stagger, 5, got) == mtwn_success && got[4] == 0.0 &&
              Near(got[2], 0.1) && Near(got[0], 0.2) && Near(got[3], 0.1 * sqrt(2.0)),
          "from the last item of a partial row");
    // Seven items in three columns: the grid is still three wide, so its
    // edges and center are the full rectangle's, and the short last row
    // lies on the bottom edge.
    stagger.columns = 3;
    stagger.origin = mtwn_staggerEdges;
    stagger.axis = mtwn_staggerBoth;
    CHECK(mtwnComputeStagger(&stagger, 7, got) == mtwn_success && got[6] == 0.0 && got[3] == 0.0 &&
              Near(got[4], 0.1),
          "a short last row on the bottom edge");
    stagger.origin = mtwn_staggerCenter;
    CHECK(mtwnComputeStagger(&stagger, 7, got) == mtwn_success && got[4] == 0.0 &&
              Near(got[6], 0.1 * sqrt(2.0)) && Near(got[1], 0.1),
          "a short last row measured to the full rectangle's center");
}

static void TestRandom(void)
{
    mtwnStagger stagger = mtwnDefaultStagger();
    stagger.origin = mtwn_staggerRandom;
    stagger.spacing = 1.0;
    stagger.seed = 42;
    enum
    {
        count = 64
    };
    double a[count];
    double b[count];
    CHECK(mtwnComputeStagger(&stagger, count, a) == mtwn_success &&
              mtwnComputeStagger(&stagger, count, b) == mtwn_success,
          "a random order");
    int seen[count] = {0};
    bool same = true;
    bool steps = true;
    for (int i = 0; i < count; ++i)
    {
        same = same && a[i] == b[i];
        int step = (int)a[i];
        steps = steps && (double)step == a[i] && step >= 0 && step < count;
        if (steps)
        {
            ++seen[step];
        }
    }
    bool permutation = steps;
    for (int i = 0; i < count && permutation; ++i)
    {
        permutation = seen[i] == 1;
    }
    CHECK(same, "the same seed, the same order");
    CHECK(permutation, "each item its own step");
    // The same bits on every platform: an order computed once and kept.
    double kept[8];
    CHECK(mtwnComputeStagger(&stagger, 8, kept) == mtwn_success &&
              NearAll(kept, (const double[]){4.0, 6.0, 1.0, 0.0, 2.0, 5.0, 7.0, 3.0}, 8),
          "the kept order");
    stagger.seed = 43;
    CHECK(mtwnComputeStagger(&stagger, count, b) == mtwn_success, "another seed");
    int moved = 0;
    for (int i = 0; i < count; ++i)
    {
        moved += a[i] != b[i];
    }
    CHECK(moved > count / 2, "another seed another order");
}

static void TestMisuse(void)
{
    mtwnStagger good = mtwnDefaultStagger();
    double got[3] = {-1.0, -1.0, -1.0};
    CHECK(mtwnComputeStagger(NULL, 3, got) == mtwn_errorInvalid, "a null stagger");
    CHECK(mtwnComputeStagger(&good, 3, NULL) == mtwn_errorInvalid, "a null out");
    mtwnStagger bad = good;
    bad.origin = mtwn_staggerRandom + 1;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid, "an unknown origin");
    bad = good;
    bad.axis = mtwn_staggerY + 1;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid, "an unknown axis");
    bad = good;
    bad.spacingKind = mtwn_staggerAmount + 1;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid, "an unknown spacing");
    bad = good;
    bad.origin = mtwn_staggerIndex;
    bad.index = 3;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid, "an index past the items");
    CHECK(mtwnComputeStagger(&bad, 0, NULL) == mtwn_success, "any index for no items");
    bad = good;
    bad.start = (double)NAN;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid, "a start not finite");
    bad = good;
    bad.spacing = HUGE_VAL;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid, "a spacing not finite");
    bad = good;
    bad.pointY = (double)NAN;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid, "a point not finite");
    bad = good;
    bad.origin = mtwn_staggerPoint;
    bad.pointX = 0x1.0p20;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_success, "a point at the limit");
    got[0] = got[1] = got[2] = -1.0;
    bad.pointX = 0x1.0p21;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid,
          "a point beyond 2^20, its distances finite");
    bad.pointX = 1e300;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid, "a point beyond 2^20");
    bad = good;
    bad.spacing = 1e308;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid,
          "a spread past the largest double");
    bad.spacingKind = mtwn_staggerAmount;
    double kept[3];
    CHECK(mtwnComputeStagger(&bad, 3, kept) == mtwn_success && isfinite(kept[2]),
          "the same spacing as an amount, finite");
    bad = good;
    bad.easing.mode = 4;
    CHECK(mtwnComputeStagger(&bad, 3, got) == mtwn_errorInvalid, "an easing no maker produced");
    // Only the index is read against the count: the other fields are
    // refused with no items too.
    bad = good;
    bad.start = (double)NAN;
    CHECK(mtwnComputeStagger(&bad, 0, NULL) == mtwn_errorInvalid, "a start not finite, no items");
    bad = good;
    bad.spacing = HUGE_VAL;
    CHECK(mtwnComputeStagger(&bad, 0, NULL) == mtwn_errorInvalid, "a spacing not finite, no items");
    bad = good;
    bad.pointX = 0x1.0p21;
    CHECK(mtwnComputeStagger(&bad, 0, NULL) == mtwn_errorInvalid, "a point beyond 2^20, no items");
    CHECK(got[0] == -1.0 && got[1] == -1.0 && got[2] == -1.0, "nothing written");
}

static double Infinite(void* context, double progress)
{
    (void)context;
    return progress > 0.5 ? HUGE_VAL : progress;
}

// Each offset is the start plus the spread times an eased distance, which
// can pass the doubles though each part is finite: refused, nothing
// written, in each order the items are walked.
static void TestOffsetsPastTheDoubles(void)
{
    double got[5] = {-1.0, -1.0, -1.0, -1.0, -1.0};
    mtwnStagger edge = mtwnDefaultStagger();
    edge.spacingKind = mtwn_staggerAmount;
    edge.start = 1e308;
    edge.spacing = 7e307;
    CHECK(mtwnComputeStagger(&edge, 3, got) == mtwn_success && got[2] == 1e308 + 7e307,
          "offsets up to the largest double");
    for (int i = 0; i < 5; ++i)
    {
        got[i] = -1.0;
    }
    mtwnStagger past = edge;
    past.spacing = 1e308;
    CHECK(mtwnComputeStagger(&past, 3, got) == mtwn_errorInvalid,
          "a start and an amount whose sum passes the doubles");
    past.spacing = -1e308;
    past.start = 1e308;
    past.origin = mtwn_staggerRandom;
    CHECK(mtwnComputeStagger(&past, 3, got) == mtwn_errorInvalid,
          "a negative amount, its nearest item past the doubles, in a random order");
    past = mtwnDefaultStagger();
    past.spacingKind = mtwn_staggerAmount;
    past.spacing = 1e300;
    past.origin = mtwn_staggerCenter;
    CHECK(mtwnMakeCubicBezierEasing(0.5, 0x1.0p1000, 0.5, 1.0, &past.easing) == mtwn_success,
          "a bezier rising far past 1");
    CHECK(mtwnComputeStagger(&past, 5, got) == mtwn_errorInvalid,
          "a bezier whose eased distance times the spread passes the doubles");
    CHECK(mtwnMakeBackEasing(mtwn_easeIn, 1e300, &past.easing) == mtwn_success,
          "a back easing dipping far below 0");
    CHECK(mtwnComputeStagger(&past, 5, got) == mtwn_errorInvalid,
          "a back easing whose dip times the spread passes the doubles");
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, Infinite, NULL, &past.easing) == mtwn_success,
          "a host easing");
    past.spacing = 1.0;
    CHECK(mtwnComputeStagger(&past, 5, got) == mtwn_errorInvalid, "a host easing giving infinity");
    int written = 0;
    for (int i = 0; i < 5; ++i)
    {
        written += got[i] != -1.0;
    }
    CHECK(written == 0, "nothing written");
}

// Finite for its first s_finiteCalls calls, then infinite: an easing
// that passes the check and gives an infinity when the offsets are
// written.
static uint32_t s_easingCalls;
static uint32_t s_finiteCalls;

static double ChangingEasing(void* context, double progress)
{
    (void)context;
    return s_easingCalls++ < s_finiteCalls ? progress : HUGE_VAL;
}

// A host easing finite for the check and infinite from each item of the
// writes in turn is refused, as a rough easing's shape is, in each order
// the items are walked: no call that succeeds writes an offset not
// finite.
static void TestEasingChangedAfterCheck(void)
{
    enum
    {
        s_count = 6
    };
    int wrong = 0;
    for (int random = 0; random < 2; ++random)
    {
        for (uint32_t at = 0; at < s_count; ++at)
        {
            mtwnStagger stagger = mtwnDefaultStagger();
            stagger.origin = random ? mtwn_staggerRandom : mtwn_staggerCenter;
            CHECK(mtwnMakeHostEasing(mtwn_easeIn, ChangingEasing, NULL, &stagger.easing) ==
                      mtwn_success,
                  "a host easing");
            double got[s_count];
            s_easingCalls = 0;
            s_finiteCalls = s_count + at;
            wrong += mtwnComputeStagger(&stagger, s_count, got) != mtwn_errorInvalid;
        }
    }
    CHECK(wrong == 0, "an easing infinite only when the offsets are written refused");
    // Finite on both passes, the same easing gives the linear offsets.
    mtwnStagger stagger = mtwnDefaultStagger();
    CHECK(mtwnMakeHostEasing(mtwn_easeIn, ChangingEasing, NULL, &stagger.easing) == mtwn_success,
          "a host easing");
    double got[s_count];
    s_easingCalls = 0;
    s_finiteCalls = 2 * s_count;
    CHECK(mtwnComputeStagger(&stagger, s_count, got) == mtwn_success && got[0] == 0.0 &&
              Near(got[s_count - 1], 0.5),
          "finite on both passes, the offsets written");
}

// Which of six offsets a transition takes as its delay, a bit each.
static uint32_t TakenAsDelays(const double* offsets)
{
    mtwnContextDef def = mtwnDefaultContextDef();
    mtwnContext* context = NULL;
    CHECK(mtwnCreateContext(&def, &context) == mtwn_success, "a context");
    uint32_t taken = 0;
    for (uint32_t i = 0; i < 6; ++i)
    {
        mtwnTargetId target;
        CHECK(mtwnCreateTarget(context, mtwn_valueScalar, (mtwnVec4){0}, &target) == mtwn_success,
              "a target");
        mtwnTransitionDef transition = mtwnDefaultTransitionDef();
        transition.target = target;
        transition.value = (mtwnVec4){1.0f, 0.0f, 0.0f, 0.0f};
        transition.delay = offsets[i];
        mtwnPlayerId player;
        taken |= (uint32_t)(mtwnStartTransition(context, &transition, &player) == mtwn_success)
                 << i;
    }
    mtwnDestroyContext(context);
    return taken;
}

// A negative spacing reverses the order as GSAP 3.15.0's distribute does:
// a row of six from the first with each -0.1 is 0.5, 0.4, ..., 0 in GSAP,
// and eased by power1.in (the quadratic) 0.5, 0.32, 0.18, 0.08, 0.02, 0,
// each GSAP's output, which it rounds to 1e-7. Neither easing goes below
// 0, so no offset does and a transition takes each as its delay.
static void TestNegativeSpacing(void)
{
    const double linear[6] = {0.5, 0.4, 0.3, 0.2, 0.1, 0.0};
    const double quad[6] = {0.5, 0.32, 0.18, 0.08, 0.02, 0.0};
    mtwnStagger stagger = mtwnDefaultStagger();
    stagger.spacing = -0.1;
    double got[6];
    CHECK(mtwnComputeStagger(&stagger, 6, got) == mtwn_success && NearAll(got, linear, 6),
          "GSAP's offsets for a negative each");
    CHECK(mtwnMakePowerEasing(mtwn_easeIn, 2.0, &stagger.easing) == mtwn_success &&
              mtwnComputeStagger(&stagger, 6, got) == mtwn_success && NearAll(got, quad, 6),
          "GSAP's offsets for a negative each, eased");
    CHECK(TakenAsDelays(got) == 0x3Fu,
          "every offset of a negative spacing taken as a transition's delay");
}

// A back in, u^2 (2.70158 u - 1.70158), is below 0 for u in (0, 0.63), so
// of six offsets from 0 those at 0.2, 0.4 and 0.6 of the way fall below
// the start with either sign of the spacing, and a transition refuses
// them until the start is raised by the dip, at most 0.1 of the spread.
static void TestDippingEasing(void)
{
    mtwnStagger stagger = mtwnDefaultStagger();
    CHECK(mtwnMakeBackEasing(mtwn_easeIn, 1.70158, &stagger.easing) == mtwn_success, "a back in");
    for (int sign = -1; sign <= 1; sign += 2)
    {
        stagger.spacing = 0.1 * sign;
        double got[6];
        stagger.start = 0.0;
        CHECK(mtwnComputeStagger(&stagger, 6, got) == mtwn_success, "a dipping easing");
        uint32_t below = 0;
        for (uint32_t i = 0; i < 6; ++i)
        {
            below |= (uint32_t)(got[i] < 0.0) << i;
        }
        uint32_t expected = sign < 0 ? 0x1Cu : 0x0Eu;
        CHECK(below == expected, "the items in the dip below the start");
        CHECK(TakenAsDelays(got) == (~expected & 0x3Fu), "refused as delays, the others taken");
        stagger.start = 0.05;
        CHECK(mtwnComputeStagger(&stagger, 6, got) == mtwn_success && TakenAsDelays(got) == 0x3Fu,
              "every one a delay once the start is raised by the dip");
    }
}

// The draw gives every place the same share. Over 3 * 2^30 places a draw
// without rejection maps 4 of the 2^32 values onto 3 places, so the
// places that are multiples of 3 would get half the draws; fairly they
// get a third.
static void TestUniformDraw(void)
{
    // The draw's exact values where it redraws: over 3 * 2^30 places a
    // quarter of the draws are taken again, here 7 of the 16. No seeded
    // order of a few items redraws (about one draw in 10^9), so these pin
    // that path.
    static const uint32_t expected[16] = {54078881u,   1457417356u, 803475172u,  1507382136u,
                                          1056809148u, 432476251u,  1330821592u, 333589940u,
                                          3091970825u, 2957148071u, 2783163489u, 1766157392u,
                                          1994327050u, 2439504859u, 343686484u,  1109527889u};
    uint64_t pinned = 7;
    bool same = true;
    for (int i = 0; i < 16; ++i)
    {
        same = same && mtwnUniformBelow(&pinned, 3u << 30) == expected[i];
    }
    CHECK(same && pinned == 0x36fbefaa6fb125eau, "the redraws' values and the draws they take");
    uint64_t state = 7;
    uint32_t multiples = 0;
    enum
    {
        draws = 120000
    };
    for (uint32_t i = 0; i < draws; ++i)
    {
        multiples += mtwnUniformBelow(&state, 3u << 30) % 3u == 0u ? 1u : 0u;
    }
    double share = (double)multiples / draws;
    CHECK(share > 0.325 && share < 0.342, "a draw over 3 * 2^30 places fair, not biased");
    // Every item at every place about equally often: 5 items, 30,000 seeds.
    uint32_t at[5][5] = {{0}};
    mtwnStagger stagger = mtwnDefaultStagger();
    stagger.origin = mtwn_staggerRandom;
    stagger.spacing = 1.0;
    for (uint64_t seed = 0; seed < 30000; ++seed)
    {
        stagger.seed = seed;
        double steps[5];
        CHECK(mtwnComputeStagger(&stagger, 5, steps) == mtwn_success, "an order");
        for (int i = 0; i < 5; ++i)
        {
            ++at[i][(int)steps[i]];
        }
    }
    bool even = true;
    for (int i = 0; i < 5; ++i)
    {
        for (int k = 0; k < 5; ++k)
        {
            even = even && at[i][k] > 5700 && at[i][k] < 6300;
        }
    }
    CHECK(even, "each item at each step about a fifth of the time");
}

int main(void)
{
    TestUniformDraw();
    TestRow();
    TestSpacing();
    TestGrid();
    TestRandom();
    TestMisuse();
    TestOffsetsPastTheDoubles();
    TestEasingChangedAfterCheck();
    TestNegativeSpacing();
    TestDippingEasing();
    return s_failures == 0 ? 0 : 1;
}
