// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// A clip track starting from what lies under it: over its first segment
// it holds its second keyframe's value and fades in from the value under
// it in its target, as a binding's weight does, scaled by the first
// keyframe's easing; its velocity takes in the moving weight. The values
// against the composition worked out by hand, the velocity against the
// change over a millisecond, the underlying another player's value, a
// color, the track read back, and the defs refused.

#include "test_harness.h"

#include "maul-tween/clip.h"
#include "maul-tween/player.h"
#include "maul-tween/target.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

static const uint64_t s_millisecond = 1000000u;

typedef struct World
{
    mtwnContext* context;
    mtwnTargetId target;
} World;

static World MakeWorld(mtwnValueKind kind, mtwnVec4 base)
{
    World w = {0};
    mtwnContextDef def = mtwnDefaultContextDef();
    CHECK(mtwnCreateContext(&def, &w.context) == mtwn_success, "a context");
    CHECK(mtwnCreateTarget(w.context, kind, base, &w.target) == mtwn_success, "a target");
    return w;
}

// Three keyframes over a second: the first's value unused, 100 at half
// way, 0 at the end; the first segment eased by easing.
static void ThreeKeys(mtwnKeyframe keys[3], mtwnEasing easing)
{
    memset(keys, 0, 3 * sizeof keys[0]);
    keys[0].value.x = 999.0f;
    keys[0].easing = easing;
    keys[1].offset = 0.5;
    keys[1].value.x = 100.0f;
    keys[1].easing = mtwnMakeLinearEasing();
    keys[2].offset = 1.0;
    keys[2].easing = mtwnMakeLinearEasing();
}

static mtwnClipId MakeClip(mtwnContext* context, const mtwnKeyframe* keys, uint32_t count,
                           mtwnValueKind kind, bool fromUnderlying)
{
    mtwnClipDef clipDef = mtwnDefaultClipDef();
    mtwnClipId clip;
    CHECK(mtwnCreateClip(context, &clipDef, &clip) == mtwn_success, "a clip");
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.keyframes = keys;
    track.keyframeCount = count;
    track.track.kind = kind;
    track.timing.duration = 1.0;
    track.fromUnderlying = fromUnderlying;
    mtwnNode node = 0;
    CHECK(mtwnClip_AddTrack(context, clip, &track, &node) == mtwn_success, "a track");
    CHECK(mtwnClip_Seal(context, clip) == mtwn_success, "sealed");
    return clip;
}

static mtwnPlayerId Play(World* w, mtwnClipId clip)
{
    mtwnBinding binding = mtwnMakeBinding(0, w->target);
    mtwnClipPlayerDef def = mtwnDefaultClipPlayerDef();
    def.clip = clip;
    def.bindings = &binding;
    def.bindingCount = 1;
    def.keep = true;
    mtwnPlayerId id = {0, 0};
    CHECK(mtwnCreateClipPlayer(w->context, &def, &id) == mtwn_success, "a player");
    return id;
}

static mtwnTargetState At(World* w, uint64_t milliseconds)
{
    CHECK(mtwnContext_Update(w->context, milliseconds * s_millisecond, NULL, 0, NULL) ==
              mtwn_success,
          "updated");
    mtwnTargetState state;
    memset(&state, 0, sizeof state);
    CHECK(mtwnTarget_GetState(w->context, w->target, &state) == mtwn_success, "the state");
    return state;
}

// From a base of 10, linear: at 0 the base, a quarter of the way the
// half-faded mix 55, then the keyframes from half way. Its velocity a
// quarter of the way is the fade's, 90 over half a second, 180 a second,
// as the change over a millisecond is.
static void TestFadesFromTheBase(void)
{
    World w = MakeWorld(mtwn_valueScalar, (mtwnVec4){10.0f, 0.0f, 0.0f, 0.0f});
    mtwnKeyframe keys[3];
    ThreeKeys(keys, mtwnMakeLinearEasing());
    (void)Play(&w, MakeClip(w.context, keys, 3, mtwn_valueScalar, true));
    CHECK(At(&w, 0).value.x == 10.0f, "at the start, the value under it");
    mtwnTargetState quarter = At(&w, 250);
    CHECK(quarter.value.x == 55.0f, "a quarter of the way, half faded to the second keyframe");
    CHECK(fabs((double)quarter.velocity.x - 180.0) <= 1e-3 * 180.0,
          "the fade's velocity, 180 a second");
    CHECK(At(&w, 500).value.x == 100.0f, "half way, the second keyframe");
    mtwnTargetState late = At(&w, 750);
    CHECK(late.value.x == 50.0f && fabs((double)late.velocity.x + 200.0) <= 1e-3 * 200.0,
          "after it, the keyframes as ever");
    mtwnDestroyContext(w.context);
}

// The same track without the start from under it plays its first
// keyframe, so the fade is the flag's alone; and an easing over the fade
// shapes the weight, kept from 0 to 1 where it overshoots.
static void TestEasedAndUnflagged(void)
{
    World w = MakeWorld(mtwn_valueScalar, (mtwnVec4){10.0f, 0.0f, 0.0f, 0.0f});
    mtwnKeyframe keys[3];
    ThreeKeys(keys, mtwnMakeLinearEasing());
    (void)Play(&w, MakeClip(w.context, keys, 3, mtwn_valueScalar, false));
    CHECK(At(&w, 0).value.x == 999.0f, "unflagged, the first keyframe");
    mtwnDestroyContext(w.context);

    w = MakeWorld(mtwn_valueScalar, (mtwnVec4){10.0f, 0.0f, 0.0f, 0.0f});
    mtwnEasing back;
    CHECK(mtwnMakeBackEasing(mtwn_easeIn, 1.70158, &back) == mtwn_success, "back in");
    ThreeKeys(keys, back);
    (void)Play(&w, MakeClip(w.context, keys, 3, mtwn_valueScalar, true));
    CHECK(At(&w, 0).value.x == 10.0f, "back in starts at the base");
    // Back in dips below 0 early on: the weight holds 0 there.
    CHECK(At(&w, 50).value.x == 10.0f, "an undershoot holds the value under it");
    double eased = 0.0;
    CHECK(mtwnSampleEasing(&back, 0.8, false, &eased) == mtwn_success, "back at 0.8");
    float expected = (float)(10.0 + eased * (100.0 - 10.0));
    CHECK(fabsf(At(&w, 400).value.x - expected) <= 1e-4f * 100.0f,
          "the fade eased by the first keyframe's easing");
    mtwnDestroyContext(w.context);
}

// What lies under it is what players made before it wrote: a holding
// player's 40, faded to 100 from there.
static void TestFadesFromAnotherPlayer(void)
{
    World w = MakeWorld(mtwn_valueScalar, (mtwnVec4){10.0f, 0.0f, 0.0f, 0.0f});
    mtwnKeyframe hold[2];
    memset(hold, 0, sizeof hold);
    hold[0].value.x = 40.0f;
    hold[0].easing = mtwnMakeLinearEasing();
    hold[1].offset = 1.0;
    hold[1].value.x = 40.0f;
    hold[1].easing = mtwnMakeLinearEasing();
    (void)Play(&w, MakeClip(w.context, hold, 2, mtwn_valueScalar, false));
    mtwnKeyframe keys[3];
    ThreeKeys(keys, mtwnMakeLinearEasing());
    (void)Play(&w, MakeClip(w.context, keys, 3, mtwn_valueScalar, true));
    CHECK(At(&w, 0).value.x == 40.0f, "at the start, the other player's value");
    CHECK(At(&w, 250).value.x == 70.0f, "a quarter of the way, half way from it to 100");
    mtwnDestroyContext(w.context);
}

// A color fades as a binding's weight mixes colors: half faded from black
// to white, the composition's middle.
static void TestColor(void)
{
    World w = MakeWorld(mtwn_valueColor, (mtwnVec4){0.0f, 0.0f, 0.0f, 1.0f});
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[0].easing = mtwnMakeLinearEasing();
    keys[1].offset = 1.0;
    keys[1].value = (mtwnVec4){1.0f, 1.0f, 1.0f, 1.0f};
    keys[1].easing = mtwnMakeLinearEasing();
    (void)Play(&w, MakeClip(w.context, keys, 2, mtwn_valueColor, true));
    mtwnTargetState start = At(&w, 0);
    CHECK(start.value.x == 0.0f && start.value.w == 1.0f, "at the start, black");
    mtwnTargetState half = At(&w, 500);
    CHECK(half.value.x > 0.0f && half.value.x < 1.0f && half.value.x == half.value.y &&
              half.value.y == half.value.z && half.value.w == 1.0f,
          "half way, a grey between");
    // Two keyframes: the whole track is its fade.
    mtwnTargetState end = At(&w, 999);
    CHECK(end.value.x > 0.99f && end.value.x < 1.0f, "just before the end, nearly white");
    mtwnDestroyContext(w.context);
}

static void TestReadBackAndRefused(void)
{
    World w = MakeWorld(mtwn_valueScalar, (mtwnVec4){0});
    mtwnKeyframe keys[3];
    ThreeKeys(keys, mtwnMakeLinearEasing());
    mtwnClipId clip = MakeClip(w.context, keys, 3, mtwn_valueScalar, true);
    mtwnClipTrack track;
    CHECK(mtwnClip_GetTrack(w.context, clip, 2, &track) == mtwn_success && track.fromUnderlying,
          "read back with its start from under it");

    mtwnClipDef clipDef = mtwnDefaultClipDef();
    mtwnClipId open;
    CHECK(mtwnCreateClip(w.context, &clipDef, &open) == mtwn_success, "another clip");
    mtwnClipTrackDef def = mtwnDefaultClipTrackDef();
    def.keyframes = keys;
    def.keyframeCount = 3;
    def.timing.duration = 1.0;
    def.fromUnderlying = true;
    mtwnNode node = 0;
    uint64_t misuse = mtwnContext_GetMisuse(w.context);
    def.keyframeCount = 1;
    CHECK(mtwnClip_AddTrack(w.context, open, &def, &node) == mtwn_errorInvalid,
          "one keyframe has no second to fade to");
    def.keyframeCount = 3;
    def.constantSpeed = true;
    CHECK(mtwnClip_AddTrack(w.context, open, &def, &node) == mtwn_errorInvalid,
          "not at constant speed");
    def.constantSpeed = false;
    def.incremental = true;
    CHECK(mtwnClip_AddTrack(w.context, open, &def, &node) == mtwn_errorInvalid, "not incremental");
    def.incremental = false;
    keys[0].kind = mtwn_segmentBezier;
    CHECK(mtwnClip_AddTrack(w.context, open, &def, &node) == mtwn_errorInvalid,
          "a first segment that is not linear");
    keys[0].kind = mtwn_segmentLinear;
    keys[1].kind = mtwn_segmentCatmullRom;
    CHECK(mtwnClip_AddTrack(w.context, open, &def, &node) == mtwn_errorInvalid,
          "a second segment reading the first keyframe");
    keys[1].kind = mtwn_segmentMonotone;
    CHECK(mtwnClip_AddTrack(w.context, open, &def, &node) == mtwn_errorInvalid,
          "nor a monotone one");
    CHECK(mtwnContext_GetMisuse(w.context) == misuse + 6, "each refusal counted");
    keys[1].kind = mtwn_segmentBezier;
    CHECK(mtwnClip_AddTrack(w.context, open, &def, &node) == mtwn_success,
          "a Bezier second segment reads no keyframe before it");
    mtwnDestroyContext(w.context);
}

int main(void)
{
    TestFadesFromTheBase();
    TestEasedAndUnflagged();
    TestFadesFromAnotherPlayer();
    TestColor();
    TestReadBackAndRefused();
    return s_failures == 0 ? 0 : 1;
}
