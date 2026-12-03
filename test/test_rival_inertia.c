// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Decay and bounded decay against Motion's inertia, run frame by frame
// under Node by tools/oracle/rivals.mjs. Ported as the physics guide
// says (rate 1000 / timeConstant a second, start velocity the amplitude
// times it, the amplitude power times the velocity or the snapped
// target's distance), the coast agrees with Motion's to rounding, scaled
// by the motion. Motion hands a bounded coast to its spring at the first
// frame that finds it past a bound, from where it is then; Maul Tween at
// the exact time it reaches the bound. So the exact time falls within the
// frame before Motion's, and from Motion's frame on Motion's values are
// Maul Tween's spring started where Motion started its own.

#include "test_harness.h"
#include "test_values.h"

#include "maul-tween/spring.h"

#include <float.h>
#include <math.h>
#include <stdint.h>

typedef struct RivalInertia
{
    // Power, time constant in ms, bounce stiffness and damping, origin,
    // velocity per second, min, max, page (NaN for none), frame in ms.
    double params[10];
} RivalInertia;

typedef struct RivalInertiaSample
{
    int inertia;
    int time;
    double value;
} RivalInertiaSample;

#include "generated/rival_inertia.h"

enum
{
    POWER,
    TIME_CONSTANT,
    STIFFNESS,
    DAMPING,
    ORIGIN,
    VELOCITY,
    MIN,
    MAX,
    PAGE,
    FRAME
};

// A case ported: its decay, the decay's start velocity, its bounce and
// its coast's scale.
typedef struct Port
{
    mtwnDecay decay;
    double velocity;
    mtwnSpring spring;
    double scale;
} Port;

static Port PortOf(const RivalInertia* r)
{
    const double* p = r->params;
    Port port;
    double rate = 1000.0 / p[TIME_CONSTANT];
    CHECK(mtwnMakeDecay(rate, &port.decay) == mtwn_success, "a decay");
    CHECK(mtwnMakeSpring(p[STIFFNESS], p[DAMPING], 1.0, &port.spring) == mtwn_success, "a spring");
    double amplitude = p[POWER] * p[VELOCITY];
    if (!isnan(p[PAGE]))
    {
        // Motion keeps the time constant and moves the amplitude to the
        // snapped target (floor(x + 0.5), as Math.round, these targets
        // being positive).
        double target = p[PAGE] * floor((p[ORIGIN] + amplitude) / p[PAGE] + 0.5);
        amplitude = target - p[ORIGIN];
    }
    port.velocity = amplitude * rate;
    port.scale = fabs(p[ORIGIN]) + fabs(amplitude);
    return port;
}

static bool Past(const RivalInertia* r, double value)
{
    return value < r->params[MIN] || value > r->params[MAX];
}

static double Nearest(const RivalInertia* r, double value)
{
    double low = r->params[MIN];
    double high = r->params[MAX];
    if (isinf(low))
    {
        return high;
    }
    if (isinf(high))
    {
        return low;
    }
    return fabs(low - value) < fabs(high - value) ? low : high;
}

static void TestInertia(void)
{
    uint32_t count = (uint32_t)(sizeof s_rivalInertias / sizeof s_rivalInertias[0]);
    uint32_t samples = (uint32_t)(sizeof s_rivalInertiaSamples / sizeof s_rivalInertiaSamples[0]);
    int coasting = 0;
    int caught = 0;
    int bouncing = 0;
    int handed = 0;
    for (uint32_t c = 0; c < count; ++c)
    {
        const RivalInertia* r = &s_rivalInertias[c];
        Port port = PortOf(r);
        double frame = r->params[FRAME];
        // Motion's hand-over: the first frame past a bound, where it
        // returns its spring's start.
        int handover = -1;
        double from = 0.0;
        double bound = 0.0;
        double handVelocity = 0.0;
        bool coastOk = true;
        bool bounceOk = true;
        for (uint32_t i = 0; i < samples; ++i)
        {
            const RivalInertiaSample* s = &s_rivalInertiaSamples[i];
            if (s->inertia != (int)c)
            {
                continue;
            }
            double seconds = s->time / 1000.0;
            if (handover < 0 && Past(r, s->value))
            {
                handover = s->time;
                from = s->value;
                bound = Nearest(r, from);
                CHECK(mtwnSampleDecay(&port.decay, r->params[ORIGIN], port.velocity, seconds, NULL,
                                      &handVelocity) == mtwn_success,
                      "the coast's velocity at the hand-over");
            }
            if (handover < 0)
            {
                double position = 0.0;
                CHECK(mtwnSampleDecay(&port.decay, r->params[ORIGIN], port.velocity, seconds,
                                      &position, NULL) == mtwn_success,
                      "the coast");
                coastOk = coastOk && fabs(position - s->value) <= 64.0 * DBL_EPSILON * port.scale;
                continue;
            }
            // Motion's spring from where its frame found the coast.
            double omega = sqrt(r->params[STIFFNESS]);
            double scale = fabs(from - bound) + fabs(handVelocity) / omega + fabs(bound);
            double offset = 0.0;
            SampleSpring(&port.spring, from - bound, handVelocity, (s->time - handover) / 1000.0,
                         &offset, NULL);
            bounceOk = bounceOk && fabs(bound + offset - s->value) <= 64.0 * DBL_EPSILON * scale;
        }
        coasting += coastOk;
        bouncing += bounceOk;
        if (handover < 0)
        {
            continue;
        }
        ++handed;
        if (handover == 0)
        {
            // A start past a bound: the spring's from the start, as Maul
            // Tween's bounded decay has it.
            caught += Past(r, r->params[ORIGIN]);
            continue;
        }
        // The exact time the coast reaches the bound lies in the frame
        // before Motion's.
        double seconds = 0.0;
        CHECK(mtwnComputeDecayCrossingTime(&port.decay, r->params[ORIGIN], port.velocity, bound,
                                           &seconds) == mtwn_success,
              "the crossing time");
        caught += seconds * 1000.0 > handover - frame && seconds * 1000.0 <= handover;
    }
    CHECK(count == 10, "every inertia the oracle wrote");
    CHECK(coasting == (int)count, "the coast within 64 ulps of its scale of Motion's");
    CHECK(handed == 5, "five handed to the spring");
    CHECK(caught == handed, "the exact crossing within the frame before Motion's hand-over");
    CHECK(bouncing == (int)count,
          "from Motion's hand-over, Maul Tween's spring from where Motion started its own");
}

int main(void)
{
    TestInertia();
    return s_failures == 0 ? 0 : 1;
}
