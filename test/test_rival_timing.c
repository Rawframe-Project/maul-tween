// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// A tween's timing against GSAP's, run under Node by
// tools/oracle/rivals.mjs: tweens of a duration, repeats, yoyo (with and
// without yoyoEase), repeat delay, time scale and power ease, translated as
// the clips guide's porting note says, sampled through mtwnComputeTiming
// at the times GSAP was seeked to. Away from an iteration's start both
// give the same eased progress to the bit. At one, GSAP shows the end of
// the iteration before and names it, Web Animations the start of the
// next: the two are the same value with yoyo, and 1 against 0 without.

#include "test_harness.h"

#include "maul-tween/easing.h"
#include "maul-tween/timing.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>

typedef struct RivalTween
{
    double duration;
    int repeat;
    int yoyo;
    int yoyoEase;
    double repeatDelay;
    double rate;
    int ease;
} RivalTween;

typedef struct RivalTimingSample
{
    int tween;
    double time;
    double ratio;
    int iteration;
} RivalTimingSample;

#include "generated/rival_timing.h"

// GSAP's none, power1.in, power2.inOut and power3.out: power(n) is the
// power easing of exponent n + 1.
static mtwnEasing RivalEase(int ease)
{
    static const struct
    {
        mtwnEaseMode mode;
        double exponent;
    } powers[] = {{mtwn_easeIn, 2.0}, {mtwn_easeInOut, 3.0}, {mtwn_easeOut, 4.0}};
    mtwnEasing easing = mtwnMakeLinearEasing();
    if (ease >= 1 && ease <= 3 &&
        mtwnMakePowerEasing(powers[ease - 1].mode, powers[ease - 1].exponent, &easing) !=
            mtwn_success)
    {
        easing = mtwnMakeLinearEasing();
    }
    return easing;
}

// The timing a port gives a GSAP tween placed at RIVAL_TWEEN_START: repeat
// r is r + 1 iterations (endless for -1), yoyo alternates, yoyoEase
// repeats the shape, the time scale is the playback rate, and both fills
// hold the ends, as GSAP renders a tween before and after it.
static mtwnTiming RivalTiming(const RivalTween* tween)
{
    mtwnTiming timing = mtwnDefaultTiming();
    timing.delay = RIVAL_TWEEN_START;
    timing.duration = tween->duration;
    timing.iterations = tween->repeat < 0 ? HUGE_VAL : (double)tween->repeat + 1.0;
    timing.repeatDelay = tween->repeatDelay;
    timing.playbackRate = tween->rate;
    timing.direction = tween->yoyo ? mtwn_directionAlternate : mtwn_directionNormal;
    timing.alternateEasing = tween->yoyoEase ? mtwn_alternateRepeatsShape : mtwn_alternateRunsBack;
    timing.fill = mtwn_fillBoth;
    timing.easing = RivalEase(tween->ease);
    return timing;
}

static void TestTweenTiming(void)
{
    int wrong = 0;
    int starts = 0;
    int count = (int)(sizeof s_rivalTimingSamples / sizeof s_rivalTimingSamples[0]);
    for (int i = 0; i < count; ++i)
    {
        const RivalTimingSample* s = &s_rivalTimingSamples[i];
        const RivalTween* tween = &s_rivalTweens[s->tween];
        mtwnTiming timing = RivalTiming(tween);
        mtwnTimingResult result;
        if (mtwnComputeTiming(&timing, s->time, false, &result) != mtwn_success)
        {
            wrong += 1;
            continue;
        }
        // GSAP counts iterations from 1; before the tween it names the first.
        double iteration = isnan(result.iteration) ? 0.0 : result.iteration;
        bool same =
            iteration + 1.0 == (double)s->iteration && result.transformedProgress == s->ratio;
        // At an iteration's start GSAP still names and shows the one before.
        bool start = iteration == (double)s->iteration &&
                     (tween->yoyo ? result.transformedProgress == s->ratio
                                  : result.transformedProgress == 0.0 && s->ratio == 1.0);
        starts += start ? 1 : 0;
        if (!same && !start && wrong++ < 5)
        {
            printf("  tween %d at %.17g: progress %.17g, iteration %g; GSAP %.17g, iteration %d\n",
                   s->tween, s->time, result.transformedProgress, result.iteration, s->ratio,
                   s->iteration);
        }
    }
    CHECK(wrong == 0, "a ported tween's progress is GSAP's but at an iteration's start");
    CHECK(starts > 0, "some samples fall on an iteration's start");
}

int main(void)
{
    TestTweenTiming();
    return s_failures == 0 ? 0 : 1;
}
