// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Sirac Ozmen
//
// Events: a played clip's
// records, counted and ordered by the time of their first crossing; an
// hour's stall over an endless repeat in one record; backwards; jumping and
// sweeping seeks; cancel; transitions; a full queue; two players' order.

#include "test_harness.h"

#include "maul-tween/easing.h"
#include "maul-tween/event.h"
#include "maul-tween/player.h"
#include "maul-tween/transition.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct World
{
    mtwnContext* context;
    mtwnClipId clip;
    mtwnTargetId target;
} World;

static mtwnPosition At(double offset)
{
    mtwnPosition position;
    memset(&position, 0, sizeof position);
    position.offset = offset;
    return position;
}

static World MakeWorld(uint32_t events)
{
    World w = {0};
    mtwnContextDef def = mtwnDefaultContextDef();
    def.eventCapacity = events;
    CHECK(mtwnCreateContext(&def, &w.context) == mtwn_success, "a context");
    mtwnClipDef clipDef = mtwnDefaultClipDef();
    CHECK(mtwnCreateClip(w.context, &clipDef, &w.clip) == mtwn_success, "a clip");
    CHECK(mtwnCreateTarget(w.context, mtwn_valueScalar, (mtwnVec4){0}, &w.target) == mtwn_success,
          "a target");
    return w;
}

static mtwnNode AddTrack(World* w, double start, double seconds, double iterations)
{
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[1].value.x = 1.0f;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.position = At(start);
    track.timing.duration = seconds;
    track.timing.iterations = iterations;
    mtwnNode node = 0;
    CHECK(mtwnClip_AddTrack(w->context, w->clip, &track, &node) == mtwn_success, "a track");
    return node;
}

static mtwnPlayerId Play(World* w, bool keep, double rate)
{
    mtwnBinding binding = mtwnMakeBinding(0, w->target);
    mtwnClipPlayerDef def = mtwnDefaultClipPlayerDef();
    def.clip = w->clip;
    def.bindings = &binding;
    def.bindingCount = 1;
    def.keep = keep;
    def.rate = rate;
    mtwnPlayerId id = {0, 0};
    CHECK(mtwnCreateClipPlayer(w->context, &def, &id) == mtwn_success, "a player");
    return id;
}

static void Update(World* w, double seconds)
{
    CHECK(mtwnContext_Update(w->context, (uint64_t)llround(seconds * 1e9), NULL, 0, NULL) ==
              mtwn_success,
          "updated");
}

static uint32_t Read(World* w, mtwnEvent* events, uint32_t capacity)
{
    uint32_t n = 0;
    CHECK(mtwnContext_ReadEvents(w->context, events, capacity, &n, NULL) == mtwn_success, "read");
    return n;
}

static bool Is(const mtwnEvent* e, mtwnEventKind kind, mtwnNode node, double host, bool backwards)
{
    return e->kind == kind && e->node == node && fabs(e->hostTime - host) <= 1e-9 &&
           e->backwards == backwards;
}

static void TestPlayed(void)
{
    World w = MakeWorld(64);
    mtwnNode track = AddTrack(&w, 0.5, 1.0, 3.0);
    mtwnNode mark = 0;
    CHECK(mtwnClip_AddMark(w.context, w.clip, MTWN_ROOT_NODE, At(2.0), 9, &mark) == mtwn_success,
          "a mark at 2");
    mtwnNode label = 0;
    CHECK(mtwnClip_AddLabel(w.context, w.clip, MTWN_ROOT_NODE, At(1.0), 4, &label) == mtwn_success,
          "a label at 1, which gives nothing");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, false, 1.0);
    mtwnEvent e[16];
    Update(&w, 0.0);
    CHECK(Read(&w, e, 16) == 1 && Is(&e[0], mtwn_eventStart, MTWN_ROOT_NODE, 0.0, false) &&
              e[0].player.index1 == p.index1 && e[0].count == 1,
          "the clip starts as the player does");
    Update(&w, 1.0);
    CHECK(Read(&w, e, 16) == 1 && Is(&e[0], mtwn_eventStart, track, 0.5, false) &&
              fabs(e[0].clipTime - 0.5) <= 1e-15 && e[0].firstIteration == 0.0,
          "the track starts at 0.5, between the updates");
    Update(&w, 10.0);
    uint32_t n = Read(&w, e, 16);
    CHECK(n == 4, "four records");
    CHECK(Is(&e[0], mtwn_eventIteration, track, 1.5, false) && e[0].count == 2 &&
              e[0].firstIteration == 1.0 && e[0].lastIteration == 2.0,
          "two iterations in one record, from 1.5");
    CHECK(Is(&e[1], mtwn_eventMark, mark, 2.0, false) && e[1].key == 9, "the mark at 2");
    CHECK(Is(&e[2], mtwn_eventEnd, MTWN_ROOT_NODE, 3.5, false) &&
              Is(&e[3], mtwn_eventEnd, track, 3.5, false),
          "the ends at 3.5, the clip's order");
    CHECK(!mtwnPlayer_IsValid(w.context, p), "and the player gone");
    mtwnDestroyContext(w.context);
}

// A context of no events makes none and skips the sweeps:
// a mark and a track's iterations and ends crossed, nothing
// recorded or dropped, each frame's value that of a twin with a queue.
static void TestNoQueue(void)
{
    World twins[2] = {MakeWorld(0), MakeWorld(64)};
    for (int k = 0; k < 2; ++k)
    {
        (void)AddTrack(&twins[k], 0.5, 1.0, 3.0);
        mtwnNode mark = 0;
        CHECK(mtwnClip_AddMark(twins[k].context, twins[k].clip, MTWN_ROOT_NODE, At(2.0), 9,
                               &mark) == mtwn_success &&
                  mtwnClip_Seal(twins[k].context, twins[k].clip) == mtwn_success,
              "a mark at 2, finished");
        (void)Play(&twins[k], true, 1.0);
    }
    uint32_t differ = 0;
    for (int f = 0; f <= 50; ++f)
    {
        mtwnVec4 values[2];
        for (int k = 0; k < 2; ++k)
        {
            Update(&twins[k], 0.1 * f);
            CHECK(mtwnTarget_GetValue(twins[k].context, twins[k].target, &values[k]) ==
                      mtwn_success,
                  "read");
        }
        differ += values[0].x != values[1].x;
    }
    CHECK(differ == 0, "every frame's value as with a queue");
    uint64_t dropped = 7;
    uint32_t count = 7;
    CHECK(mtwnContext_ReadEvents(twins[0].context, NULL, 0, &count, &dropped) == mtwn_success &&
              count == 0 && dropped == 0 && mtwnContext_GetEventCount(twins[0].context) == 0,
          "nothing recorded, nothing dropped");
    CHECK(mtwnContext_GetEventCount(twins[1].context) > 0, "its twin's queue holds records");
    mtwnDestroyContext(twins[0].context);
    mtwnDestroyContext(twins[1].context);
}

static void TestStall(void)
{
    World w = MakeWorld(16);
    mtwnNode track = AddTrack(&w, 0.0, 0.01, HUGE_VAL);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    Play(&w, true, 1.0);
    Update(&w, 0.0);
    mtwnEvent e[16];
    Read(&w, e, 16);
    Update(&w, 3600.0);
    uint32_t n = Read(&w, e, 16);
    CHECK(n == 1 && e[0].kind == mtwn_eventIteration && e[0].node == track &&
              e[0].count >= 359999 && e[0].count <= 360000 && e[0].firstIteration == 1.0,
          "an hour over a 10 ms endless repeat: one record, counted");
    mtwnDestroyContext(w.context);
}

static void TestBackwards(void)
{
    World w = MakeWorld(16);
    mtwnNode track = AddTrack(&w, 1.0, 1.0, 1.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, true, -1.0);
    Update(&w, 0.0);
    mtwnEvent e[16];
    uint32_t n = Read(&w, e, 16);
    CHECK(n == 2 && Is(&e[0], mtwn_eventStart, MTWN_ROOT_NODE, 0.0, true) &&
              Is(&e[1], mtwn_eventStart, track, 0.0, true) && e[1].clipTime == 2.0,
          "played backwards from the end: both start, going back");
    Update(&w, 1.5);
    n = Read(&w, e, 16);
    CHECK(n == 1 && Is(&e[0], mtwn_eventEnd, track, 1.0, true),
          "the track ends at its start, going back");
    Update(&w, 5.0);
    n = Read(&w, e, 16);
    CHECK(n == 1 && Is(&e[0], mtwn_eventEnd, MTWN_ROOT_NODE, 2.0, true) &&
              mtwnPlayer_IsValid(w.context, p),
          "and the clip at 0, kept");
    CHECK(mtwnClipPlayer_Seek(w.context, p, 1.0) == mtwn_success && Read(&w, e, 16) == 1 &&
              e[0].kind == mtwn_eventSeek && e[0].backwards,
          "a backward player's seek, backwards");
    mtwnDestroyContext(w.context);
}

// Iteration records at the time an iteration's start is reached, played
// backwards by the player or by the node's own rate: made at that time,
// they name the iteration left, which the target still shows there.
static void TestIterationLeftBackwards(void)
{
    static const double s_rates[2][2] = {{-1.0, 1.0}, {1.0, -1.0}};
    for (int i = 0; i < 2; ++i)
    {
        World w = MakeWorld(16);
        mtwnKeyframe keys[2];
        memset(keys, 0, sizeof keys);
        keys[1].offset = 1.0;
        keys[1].value.x = 1.0f;
        keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
        mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
        track.keyframes = keys;
        track.keyframeCount = 2;
        track.timing.duration = 1.0;
        track.timing.iterations = 3.0;
        track.timing.playbackRate = s_rates[i][1];
        mtwnNode node = 0;
        CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &node) == mtwn_success, "a track");
        CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
        (void)Play(&w, true, s_rates[i][0]);
        mtwnEvent e[16];
        Update(&w, 0.0);
        (void)Read(&w, e, 16);
        Update(&w, 1.0);
        uint32_t n = Read(&w, e, 16);
        mtwnVec4 value = {0};
        CHECK(mtwnTarget_GetValue(w.context, w.target, &value) == mtwn_success, "read");
        CHECK(n == 1 && Is(&e[0], mtwn_eventIteration, node, 1.0, i == 0) &&
                  e[0].firstIteration == 2.0 && value.x == 0.0f,
              "at the start left: the iteration left, shown at its start");
        Update(&w, 1.25);
        CHECK(Read(&w, e, 16) == 0 &&
                  mtwnTarget_GetValue(w.context, w.target, &value) == mtwn_success &&
                  value.x == 0.75f,
              "and the one before it after, with no second record");
        mtwnDestroyContext(w.context);
    }
}

// A track of iterations of d seconds from iteration start s, alone or in
// a timeline alternating parentIterations of parentSeconds, swept from a
// to b once paused: its iteration records then, each way.
static uint32_t IterationsSwept(double parentSeconds, double parentIterations, double d, double n,
                                double s, double a, double b, mtwnEvent* out, uint32_t capacity)
{
    World w = MakeWorld(32);
    mtwnNode parent = 0;
    if (parentSeconds > 0.0)
    {
        mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
        group.autoDuration = false;
        group.timing.duration = parentSeconds;
        group.timing.iterations = parentIterations;
        group.timing.direction = mtwn_directionAlternate;
        group.timing.fill = mtwn_fillBoth;
        CHECK(mtwnClip_AddTimeline(w.context, w.clip, &group, &parent) == mtwn_success, "a parent");
    }
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.parent = parent != 0 ? parent : track.parent;
    track.timing.duration = d;
    track.timing.iterations = n;
    track.timing.iterationStart = s;
    track.timing.fill = mtwn_fillBoth;
    mtwnNode node = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &node) == mtwn_success, "a track");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, true, 1.0);
    CHECK(mtwnClipPlayer_Pause(w.context, p) == mtwn_success, "paused");
    mtwnEvent e[32];
    Update(&w, 0.0);
    CHECK(mtwnClipPlayer_Sweep(w.context, p, a) == mtwn_success, "swept to the start");
    (void)Read(&w, e, 32);
    CHECK(mtwnClipPlayer_Sweep(w.context, p, b) == mtwn_success, "swept");
    uint32_t n32 = Read(&w, e, 32);
    uint32_t kept = 0;
    for (uint32_t i = 0; i < n32 && kept < capacity; ++i)
    {
        if (e[i].kind == mtwn_eventIteration && e[i].node == node)
        {
            out[kept++] = e[i];
        }
    }
    mtwnDestroyContext(w.context);
    return kept;
}

// An iteration record names the iteration entered going forwards and the
// one left going backwards, however its boundary falls on the doubles. A
// first crossing's time is the double past it, toward the sweep's end, a
// last's the double before it: where the boundary is no double the
// timing there reports the iteration after the crossing at the first, the
// one before at the last.
static void TestIterationNamedBetweenDoubles(void)
{
    mtwnEvent e[8];
    // Boundaries that are doubles: 0.5 s iterations from half way start
    // the second at 0.25 s.
    uint32_t n = IterationsSwept(0.0, 0.0, 0.5, 3.0, 0.5, 0.45, 0.1, e, 8);
    CHECK(n == 1 && e[0].backwards && e[0].firstIteration == 1.0 && e[0].lastIteration == 1.0,
          "at a boundary a double holds, the one left");
    // 0.1 s iterations from 0 start their fourth at 3 * 0.1 =
    // 0.30000000000000001665 s, no double. Back over it, the one left.
    n = IterationsSwept(0.0, 0.0, 0.1, 5.0, 0.0, 0.38, 0.25, e, 8);
    CHECK(n == 1 && e[0].backwards && e[0].count == 1 && e[0].firstIteration == 3.0 &&
              e[0].lastIteration == 3.0,
          "back over a boundary no double holds, the one left");
    // Forwards over the starts at 0.1, 0.2 and 0.30000000000000001665, the
    // last of them the one entered.
    n = IterationsSwept(0.0, 0.0, 0.1, 5.0, 0.0, 0.05, 0.38, e, 8);
    CHECK(n == 1 && !e[0].backwards && e[0].count == 3 && e[0].firstIteration == 1.0 &&
              e[0].lastIteration == 3.0,
          "forwards over a boundary no double holds, the one entered last");
    // In a parent's reversed iteration the track runs back as the clip
    // runs on: from 1.25 s to 1.35 s it goes from 0.75 s to 0.65 s, back
    // over the start of iteration 7, which no double holds.
    n = IterationsSwept(1.0, 2.0, 0.1, 10.0, 0.0, 1.25, 1.35, e, 8);
    CHECK(n == 1 && e[0].backwards && e[0].firstIteration == 7.0 && e[0].lastIteration == 7.0,
          "back under a reversed parent, the one left");
    // Where the parent turns back, at 1.5 s, the track touches the start
    // of iteration 3 (3 * 0.5 s) and leaves it again: both records there,
    // each naming 3, the one entered and the one left.
    n = IterationsSwept(1.5, 2.0, 0.5, 4.0, 0.0, 1.9, 1.1, e, 8);
    CHECK(n == 2 && e[0].clipTime == 1.5 && e[1].clipTime == 1.5 && e[0].firstIteration == 3.0 &&
              e[1].firstIteration == 3.0 && e[0].backwards != e[1].backwards,
          "where a parent turns back at a start, that start's iteration both ways");
}

// Going backwards an iteration record names the iteration left, at the
// exact crossing. 0.4 s iterations from a quarter way end their first at
// (1 - 0.25) * 0.4 = 0.30000000000000001665 s, which is no double: a sweep
// back crosses it at the double below, 0.29999999999999998890, where the
// timing reports iteration 0; the record still names 1. And where the
// boundary is a double (0.5 s from half way: 0.25 s), at it, the same.
static void TestIterationLeftAtTheExactCrossing(void)
{
    const double durations[2] = {0.4, 0.5};
    const double starts[2] = {0.25, 0.5};
    const double crossings[2] = {0x1.3333333333333p-2, 0.25};
    for (int i = 0; i < 2; ++i)
    {
        World w = MakeWorld(16);
        mtwnKeyframe keys[2];
        memset(keys, 0, sizeof keys);
        keys[1].offset = 1.0;
        keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
        mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
        track.keyframes = keys;
        track.keyframeCount = 2;
        track.timing.duration = durations[i];
        track.timing.iterations = 3.0;
        track.timing.iterationStart = starts[i];
        mtwnNode node = 0;
        CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &node) == mtwn_success, "a track");
        CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
        mtwnPlayerId p = Play(&w, true, 1.0);
        CHECK(mtwnClipPlayer_Pause(w.context, p) == mtwn_success, "paused");
        mtwnEvent e[16];
        Update(&w, 0.0);
        CHECK(mtwnClipPlayer_Sweep(w.context, p, 0.45) == mtwn_success, "swept on");
        (void)Read(&w, e, 16);
        CHECK(mtwnClipPlayer_Sweep(w.context, p, 0.1) == mtwn_success, "swept back");
        uint32_t n = Read(&w, e, 16);
        uint32_t found = 0;
        for (uint32_t k = 0; k < n; ++k)
        {
            found += e[k].kind == mtwn_eventIteration && e[k].node == node && e[k].backwards &&
                             e[k].clipTime == crossings[i] && e[k].firstIteration == 1.0 &&
                             e[k].lastIteration == 1.0
                         ? 1u
                         : 0u;
        }
        CHECK(found == 1, i == 0 ? "at the double below a boundary no double holds: iteration 1"
                                 : "at a boundary a double holds: iteration 1");
        mtwnDestroyContext(w.context);
    }
}

static void TestSeeks(void)
{
    World w = MakeWorld(16);
    mtwnNode track = AddTrack(&w, 1.0, 1.0, 1.0);
    mtwnNode mark = 0;
    CHECK(mtwnClip_AddMark(w.context, w.clip, MTWN_ROOT_NODE, At(3.0), 1, &mark) == mtwn_success,
          "a mark at 3");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, true, 1.0);
    Update(&w, 0.0);
    Update(&w, 0.5);
    mtwnEvent e[16];
    Read(&w, e, 16);
    CHECK(mtwnClipPlayer_Seek(w.context, p, 2.5) == mtwn_success, "a seek");
    uint32_t n = Read(&w, e, 16);
    CHECK(n == 1 && Is(&e[0], mtwn_eventSeek, MTWN_ROOT_NODE, 0.5, false) && e[0].clipTime == 2.5,
          "a seek record at once");
    Update(&w, 0.75);
    CHECK(Read(&w, e, 16) == 0, "the track it jumped over gave nothing");
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 0.0) == mtwn_success, "a sweep back to 0");
    n = Read(&w, e, 16);
    CHECK(n == 4 && e[0].kind == mtwn_eventStart && e[0].node == MTWN_ROOT_NODE && e[0].backwards &&
              e[1].kind == mtwn_eventStart && e[1].node == track && e[1].backwards &&
              e[2].kind == mtwn_eventEnd && e[2].node == track && e[3].kind == mtwn_eventEnd &&
              e[3].node == MTWN_ROOT_NODE && e[3].clipTime == 0.0,
          "back from past the end: the clip's end, the track back, the clip's start");
    CHECK(mtwnClipPlayer_Finish(w.context, p) == mtwn_success, "finished by hand");
    n = Read(&w, e, 16);
    CHECK(n == 4 && e[0].node == MTWN_ROOT_NODE && e[0].kind == mtwn_eventStart &&
              e[3].kind == mtwn_eventEnd && e[3].node == track,
          "finishing crosses what lies before the end");
    CHECK(mtwnClipPlayer_Cancel(w.context, p) == mtwn_success, "canceled");
    n = Read(&w, e, 16);
    CHECK(n == 1 && e[0].kind == mtwn_eventCancel, "a cancel record");
    CHECK(mtwnClipPlayer_Cancel(w.context, p) == mtwn_success && Read(&w, e, 16) == 0,
          "an idle player's cancel makes none");
    mtwnDestroyContext(w.context);
}

// An idle player swept or finished to its clip's end, a mark there: both
// cross what lies at the time reached, as a first update does, the mark
// included, with no seek record.
static uint32_t IdleTo(bool sweep, mtwnEvent* e, uint32_t capacity)
{
    World w = MakeWorld(16);
    (void)AddTrack(&w, 0.0, 3.0, 1.0);
    mtwnNode mark = 0;
    CHECK(mtwnClip_AddMark(w.context, w.clip, MTWN_ROOT_NODE, At(3.0), 7, &mark) == mtwn_success,
          "a mark at the end");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, true, 1.0);
    Update(&w, 0.0);
    Update(&w, 0.5);
    CHECK(mtwnClipPlayer_Cancel(w.context, p) == mtwn_success, "canceled");
    (void)Read(&w, e, capacity);
    CHECK((sweep ? mtwnClipPlayer_Sweep(w.context, p, 3.0) : mtwnClipPlayer_Finish(w.context, p)) ==
              mtwn_success,
          "swept or finished");
    uint32_t n = Read(&w, e, capacity);
    mtwnDestroyContext(w.context);
    return n;
}

static void TestIdleSweep(void)
{
    mtwnEvent swept[16];
    mtwnEvent finished[16];
    uint32_t n = IdleTo(true, swept, 16);
    uint32_t m = IdleTo(false, finished, 16);
    bool same = n == m;
    bool mark = false;
    bool seek = false;
    for (uint32_t i = 0; i < n && same; ++i)
    {
        same = Is(&swept[i], finished[i].kind, finished[i].node, finished[i].hostTime,
                  finished[i].backwards) &&
               swept[i].key == finished[i].key && swept[i].clipTime == finished[i].clipTime;
        mark = mark || (swept[i].kind == mtwn_eventMark && swept[i].key == 7 &&
                        swept[i].clipTime == 3.0 && swept[i].hostTime == 0.5);
        seek = seek || swept[i].kind == mtwn_eventSeek;
    }
    CHECK(n == 3 && same, "an idle player swept to the end records what finishing it does");
    CHECK(mark && !seek, "the mark at the time reached, and no seek record");
}

// A span gives a start and an end record with its key as playback
// crosses its start and end, each way; it neither lengthens its parent
// nor becomes the previous child a position counts from; and a duration
// that is not above 0, or not finite, is refused.
static void TestSpans(void)
{
    World w = MakeWorld(16);
    mtwnNode track = AddTrack(&w, 0.0, 2.0, 1.0);
    mtwnNode span = 0;
    CHECK(mtwnClip_AddSpan(w.context, w.clip, MTWN_ROOT_NODE, At(0.5), 0.5, 9, &span) ==
              mtwn_success,
          "a span from 0.5 to 1");
    mtwnNode late = 0;
    CHECK(mtwnClip_AddSpan(w.context, w.clip, MTWN_ROOT_NODE, At(1.75), 1.0, 10, &late) ==
              mtwn_success,
          "one past the clip's end");
    mtwnClipTrackDef def = mtwnDefaultClipTrackDef();
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    def.keyframes = keys;
    def.keyframeCount = 2;
    def.timing.duration = 0.25;
    def.position.kind = mtwn_positionAfterPrevious;
    mtwnNode after = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &def, &after) == mtwn_success, "a track after");
    uint64_t misuse = mtwnContext_GetMisuse(w.context);
    mtwnNode refused = 0;
    CHECK(mtwnClip_AddSpan(w.context, w.clip, MTWN_ROOT_NODE, At(0.5), 0.0, 1, &refused) ==
                  mtwn_errorInvalid &&
              mtwnClip_AddSpan(w.context, w.clip, MTWN_ROOT_NODE, At(0.5), -1.0, 1, &refused) ==
                  mtwn_errorInvalid &&
              mtwnClip_AddSpan(w.context, w.clip, MTWN_ROOT_NODE, At(0.5), (double)NAN, 1,
                               &refused) == mtwn_errorInvalid &&
              mtwnClip_AddSpan(w.context, w.clip, MTWN_ROOT_NODE, At(0.5), HUGE_VAL, 1, &refused) ==
                  mtwn_errorInvalid &&
              refused == 0 && mtwnContext_GetMisuse(w.context) == misuse + 4,
          "no span of no time, of a negative, NaN or infinite time");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    double duration = 0.0;
    CHECK(mtwnClip_GetDuration(w.context, w.clip, &duration) == mtwn_success && duration == 2.25,
          "the spans lengthen nothing: the track after follows the first track");
    mtwnClipTrack read;
    CHECK(mtwnClip_GetTrack(w.context, w.clip, after, &read) == mtwn_success && read.start == 2.0,
          "the track after counts from the track before the spans");
    mtwnClipNodeInfo info;
    CHECK(mtwnClip_GetNode(w.context, w.clip, span, &info) == mtwn_success &&
              info.kind == mtwn_nodeSpan && info.start == 0.5 && info.end == 1.0 && info.key == 9 &&
              info.timing.duration == 0.5,
          "read back: its kind, start, end, key and duration");
    (void)track;
    mtwnPlayerId p = Play(&w, true, 1.0);
    mtwnEvent e[16];
    Update(&w, 0.0);
    (void)Read(&w, e, 16);
    Update(&w, 0.75);
    uint32_t n = Read(&w, e, 16);
    bool started = false;
    for (uint32_t i = 0; i < n; ++i)
    {
        started = started || (Is(&e[i], mtwn_eventStart, span, 0.5, false) && e[i].key == 9);
    }
    CHECK(started, "its start with its key, at the time it was crossed");
    Update(&w, 1.25);
    n = Read(&w, e, 16);
    bool ended = false;
    for (uint32_t i = 0; i < n; ++i)
    {
        ended = ended || (Is(&e[i], mtwn_eventEnd, span, 1.0, false) && e[i].key == 9);
    }
    CHECK(ended, "its end with its key");
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 0.25) == mtwn_success, "swept back before it");
    n = Read(&w, e, 16);
    uint32_t back = 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        back += e[i].node == span && e[i].key == 9 && e[i].backwards ? 1u : 0u;
    }
    CHECK(back == 2, "back across it: entered from after it, then left before it");
    mtwnDestroyContext(w.context);
}

// The place of a node's record of a kind and way among n read, n if none.
static uint32_t PlaceOf(const mtwnEvent* e, uint32_t n, mtwnEventKind kind, mtwnNode node,
                        bool backwards)
{
    uint32_t i = 0;
    while (i < n && !(e[i].kind == kind && e[i].node == node && e[i].backwards == backwards))
    {
        ++i;
    }
    return i;
}

// Whether a node's record of one kind and way comes before its record of
// another, both read.
static bool InOrder(const mtwnEvent* e, uint32_t n, mtwnNode node, mtwnEventKind firstKind,
                    bool firstBackwards, mtwnEventKind thenKind, bool thenBackwards)
{
    uint32_t first = PlaceOf(e, n, firstKind, node, firstBackwards);
    uint32_t then = PlaceOf(e, n, thenKind, node, thenBackwards);
    return first < n && then < n && first < then;
}

// Where a pass of a repeating timeline ends and the next begins, or an
// alternating one turns, a node that lasts is left and entered at one
// time: its end comes first, so a host that holds its state from the
// records holds the one it is in. A node of no duration is entered first.
static void TestLeftBeforeEntered(void)
{
    for (int alternate = 0; alternate < 2; ++alternate)
    {
        World w = MakeWorld(32);
        mtwnClipTimelineDef def = mtwnDefaultClipTimelineDef();
        def.timing.iterations = HUGE_VAL;
        def.timing.duration = 1.0;
        def.timing.direction = alternate ? mtwn_directionAlternate : mtwn_directionNormal;
        def.autoDuration = false;
        mtwnNode loop = 0;
        CHECK(mtwnClip_AddTimeline(w.context, w.clip, &def, &loop) == mtwn_success, "a loop");
        mtwnKeyframe keys[2];
        memset(keys, 0, sizeof keys);
        keys[1].offset = 1.0;
        keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
        mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
        track.parent = loop;
        track.keyframes = keys;
        track.keyframeCount = 2;
        track.position = At(0.0);
        track.timing.duration = 1.0;
        mtwnNode whole = 0;
        CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &whole) == mtwn_success,
              "a track of the whole pass");
        track.position = At(0.25);
        track.timing.duration = 0.0;
        mtwnNode instant = 0;
        CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &instant) == mtwn_success,
              "a track of no duration");
        mtwnNode span = 0;
        CHECK(mtwnClip_AddSpan(w.context, w.clip, loop, At(0.0), 1.0, 7, &span) == mtwn_success,
              "a span of the whole pass");
        CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
        mtwnPlayerId p = Play(&w, true, 1.0);
        mtwnEvent e[32];
        Update(&w, 0.0);
        (void)Read(&w, e, 32);
        Update(&w, 0.5);
        (void)Read(&w, e, 32);
        // Past 1: a new pass, or the turn back.
        Update(&w, 1.5);
        uint32_t n = Read(&w, e, 32);
        bool ok = true;
        for (int k = 0; k < 2; ++k)
        {
            mtwnNode node = k == 0 ? whole : span;
            ok = ok && InOrder(e, n, node, mtwn_eventEnd, false, mtwn_eventStart, alternate != 0);
        }
        // Crossed in a new pass; a turn at 1 from 0.5 does not reach it.
        ok = ok &&
             (alternate || InOrder(e, n, instant, mtwn_eventStart, false, mtwn_eventEnd, false));
        CHECK(ok, alternate ? "turning at its end: left, then entered from after it"
                            : "a new pass: the last left, then the next entered");
        if (alternate)
        {
            // Past 2, where it turns at its start.
            Update(&w, 2.5);
            n = Read(&w, e, 32);
            ok = true;
            for (int k = 0; k < 2; ++k)
            {
                mtwnNode node = k == 0 ? whole : span;
                ok = ok && InOrder(e, n, node, mtwn_eventEnd, true, mtwn_eventStart, false);
            }
            CHECK(ok, "turning at its start: left before it, then entered");
        }
        else
        {
            // Back past 1, from the second pass into the first.
            CHECK(mtwnClipPlayer_SetRate(w.context, p, -1.0) == mtwn_success, "backwards");
            // The rate is taken at the next update: on to 1.6, then back to 0.8.
            Update(&w, 1.6);
            (void)Read(&w, e, 32);
            Update(&w, 2.4);
            n = Read(&w, e, 32);
            ok = true;
            for (int k = 0; k < 2; ++k)
            {
                mtwnNode node = k == 0 ? whole : span;
                ok = ok && InOrder(e, n, node, mtwn_eventEnd, true, mtwn_eventStart, true);
            }
            ok = ok && InOrder(e, n, instant, mtwn_eventStart, true, mtwn_eventEnd, true);
            CHECK(ok, "backwards into the last pass: left, then entered from after it");
        }
        mtwnDestroyContext(w.context);
    }
}

// A node that lasts but is passed over at one time is entered first, either
// way: under a stepped timeline whose time jumps over it, and where its
// start and end are one double.
static void TestPassedOverAtOnce(void)
{
    for (int far = 0; far < 2; ++far)
    {
        for (int back = 0; back < 2; ++back)
        {
            World w = MakeWorld(32);
            mtwnClipTimelineDef def = mtwnDefaultClipTimelineDef();
            if (!far)
            {
                // Its time holds 0 until 0.5, then jumps to 0.5, over the
                // track at [0.1, 0.3].
                def.autoDuration = false;
                def.timing.duration = 1.0;
                CHECK(mtwnMakeStepsEasing(2, mtwn_jumpEnd, &def.timing.easing) == mtwn_success,
                      "two steps");
            }
            mtwnNode timeline = 0;
            CHECK(mtwnClip_AddTimeline(w.context, w.clip, &def, &timeline) == mtwn_success,
                  "a timeline");
            mtwnKeyframe keys[2];
            memset(keys, 0, sizeof keys);
            keys[1].offset = 1.0;
            keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
            mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
            track.parent = timeline;
            track.keyframes = keys;
            track.keyframeCount = 2;
            // 1 s at 2^60, where a double is 256 s apart from the next.
            track.position = At(far ? 0x1p60 : 0.1);
            track.timing.duration = far ? 1.0 : 0.2;
            mtwnNode node = 0;
            CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &node) == mtwn_success, "a track");
            CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
            mtwnPlayerId p = Play(&w, true, 1.0);
            double at = far ? 0x1p60 : 0.5;
            double step = far ? 1024.0 : 0.1;
            mtwnEvent e[32];
            Update(&w, 0.0);
            CHECK(mtwnClipPlayer_Seek(w.context, p, back ? at + step : at - step) == mtwn_success,
                  "sought");
            Update(&w, 0.001);
            (void)Read(&w, e, 32);
            CHECK(mtwnClipPlayer_Sweep(w.context, p, back ? at - step : at + step) == mtwn_success,
                  "swept");
            Update(&w, 0.002);
            uint32_t n = Read(&w, e, 32);
            uint32_t start = PlaceOf(e, n, mtwn_eventStart, node, back != 0);
            uint32_t end = PlaceOf(e, n, mtwn_eventEnd, node, back != 0);
            // Backwards over the step, the time is the double before 0.5.
            CHECK(start < n && end < n && e[start].clipTime == e[end].clipTime &&
                      fabs(e[start].clipTime - at) <= 0x1p-52 * at,
                  "entered and left at one time");
            CHECK(start < end, far ? "start and end one double: entered, then left"
                                   : "jumped over: entered, then left");
            mtwnDestroyContext(w.context);
        }
    }
}

static void TestRewindAndRates(void)
{
    World w = MakeWorld(16);
    mtwnNode mark = 0;
    AddTrack(&w, 0.0, 4.0, 1.0);
    CHECK(mtwnClip_AddMark(w.context, w.clip, MTWN_ROOT_NODE, At(1.0), 1, &mark) == mtwn_success,
          "a mark at 1");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, true, 2.0);
    mtwnEvent e[16];
    Update(&w, 0.0);
    Read(&w, e, 16);
    // The rate set now waits for the next update; the old one ran till then.
    CHECK(mtwnClipPlayer_SetRate(w.context, p, 1.0) == mtwn_success, "slower, pending");
    Update(&w, 1.0);
    uint32_t n = Read(&w, e, 16);
    CHECK(n == 1 && e[0].kind == mtwn_eventMark && fabs(e[0].hostTime - 0.5) <= 1e-12,
          "the mark crossed at 0.5, at the rate that ran");
    Update(&w, 10.0);
    Read(&w, e, 16);
    CHECK(mtwnClipPlayer_Play(w.context, p) == mtwn_success, "played again from its end");
    Update(&w, 11.0);
    n = Read(&w, e, 16);
    CHECK(n == 2 && e[0].kind == mtwn_eventStart && !e[0].backwards &&
              e[0].node == MTWN_ROOT_NODE && e[1].kind == mtwn_eventStart && !e[1].backwards,
          "rewound: it starts afresh, nothing crossed back");
    mtwnDestroyContext(w.context);
}

// A player made at rate 0 sweeps its first time forwards, as one at a
// positive rate does: given rate 1 later, it does not turn, so what lay at
// its first time is not crossed again.
static void TestRateZeroFirst(void)
{
    World w = MakeWorld(16);
    AddTrack(&w, 0.0, 4.0, 1.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, true, 0.0);
    mtwnEvent e[16];
    Update(&w, 0.0);
    CHECK(Read(&w, e, 16) == 2 && e[0].kind == mtwn_eventStart && !e[0].backwards,
          "held at 0, the clip and its track start");
    CHECK(mtwnClipPlayer_SetRate(w.context, p, 1.0) == mtwn_success, "rate 1, pending");
    Update(&w, 1.0);
    Update(&w, 2.0);
    uint32_t n = Read(&w, e, 16);
    bool again = false;
    for (uint32_t i = 0; i < n; ++i)
    {
        again = again || e[i].kind == mtwn_eventStart;
    }
    CHECK(!again, "moving on, nothing at 0 starts again");
    mtwnDestroyContext(w.context);
}

// Counts as large as a record holds: 2^64 - 2048 crossings, the largest
// double below 2^64, exactly; 2^65 and 2^64 at UINT64_MAX.
static void TestCountAtTheTop(void)
{
    World w = MakeWorld(16);
    mtwnNode track = AddTrack(&w, 0.0, 0x1p-60, 0x1p67);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, true, 1.0);
    CHECK(mtwnClipPlayer_Pause(w.context, p) == mtwn_success, "paused");
    mtwnEvent e[16];
    Update(&w, 0.0);
    Read(&w, e, 16);
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 16.0 - 0x1p-49) == mtwn_success, "swept");
    uint32_t n = Read(&w, e, 16);
    CHECK(n == 1 && e[0].kind == mtwn_eventIteration && e[0].node == track &&
              e[0].count == 18446744073709549568u,
          "2^64 - 2048 iterations, exactly");
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 48.0) == mtwn_success, "swept on");
    n = Read(&w, e, 16);
    CHECK(n == 1 && e[0].kind == mtwn_eventIteration && e[0].count == UINT64_MAX,
          "2^65 more, as many as a record holds");
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 64.0) == mtwn_success, "swept to 64");
    n = Read(&w, e, 16);
    CHECK(n == 1 && e[0].count == UINT64_MAX, "2^64 exactly, one too many");
    mtwnDestroyContext(w.context);
}

static void TestSameTime(void)
{
    World w = MakeWorld(16);
    mtwnNode mark = 0;
    AddTrack(&w, 0.0, 4.0, 1.0);
    CHECK(mtwnClip_AddMark(w.context, w.clip, MTWN_ROOT_NODE, At(1.0), 1, &mark) == mtwn_success,
          "a mark at 1");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId first = Play(&w, true, 1.0);
    mtwnEvent e[16];
    Update(&w, 0.0);
    Read(&w, e, 16);
    mtwnPlayerId second = Play(&w, true, 1.0);
    // At 1 the first crosses its mark as the second starts.
    Update(&w, 1.0);
    uint32_t n = Read(&w, e, 16);
    CHECK(n == 3 && e[0].player.index1 == first.index1 && e[0].kind == mtwn_eventMark &&
              e[1].player.index1 == second.index1 && e[1].kind == mtwn_eventStart,
          "one time: the first player's records first, whatever their place");
    mtwnDestroyContext(w.context);
}

static void TestTransitions(void)
{
    World w = MakeWorld(16);
    mtwnTransitionDef def = mtwnDefaultTransitionDef();
    def.target = w.target;
    def.value = (mtwnVec4){1.0f, 0, 0, 0};
    def.easing = mtwnMakeLinearEasing();
    def.duration = 1.0;
    def.delay = 0.5;
    mtwnPlayerId t;
    CHECK(mtwnStartTransition(w.context, &def, &t) == mtwn_success, "a transition");
    mtwnEvent e[16];
    Update(&w, 10.0);
    CHECK(Read(&w, e, 16) == 0, "in its delay, nothing");
    Update(&w, 12.0);
    uint32_t n = Read(&w, e, 16);
    CHECK(n == 2 && Is(&e[0], mtwn_eventStart, 0, 10.5, false) &&
              Is(&e[1], mtwn_eventEnd, 0, 11.5, false) && e[1].player.index1 == t.index1,
          "its start after the delay and its end, both in one update");
    CHECK(mtwnStartTransition(w.context, &def, &t) == mtwn_success, "another");
    mtwnPlayerId second;
    CHECK(mtwnStartTransition(w.context, &def, &second) == mtwn_success, "replacing it");
    n = Read(&w, e, 16);
    CHECK(n == 1 && e[0].kind == mtwn_eventCancel && e[0].player.index1 == t.index1,
          "the replaced one canceled");
    mtwnDestroyContext(w.context);
}

static void TestQueue(void)
{
    World w = MakeWorld(2);
    AddTrack(&w, 0.5, 1.0, 1.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    Play(&w, true, 1.0);
    Update(&w, 0.0);
    Update(&w, 5.0);
    CHECK(mtwnContext_GetEventCount(w.context) == 2 && mtwnContext_GetEventsDropped(w.context) == 2,
          "four records into two places: two dropped");
    mtwnEvent e[2];
    CHECK(Read(&w, e, 1) == 1 && e[0].node == MTWN_ROOT_NODE &&
              mtwnContext_GetEventCount(w.context) == 1,
          "read one at a time, the oldest first");
    uint32_t n = 0;
    CHECK(mtwnContext_ReadEvents(w.context, NULL, 1, &n, NULL) == mtwn_errorInvalid &&
              mtwnContext_ReadEvents(w.context, e, 2, NULL, NULL) == mtwn_errorInvalid &&
              mtwnContext_ReadEvents(NULL, e, 2, &n, NULL) == mtwn_errorInvalid,
          "refusals");
    CHECK(mtwnContext_ReadEvents(w.context, NULL, 0, &n, NULL) == mtwn_success && n == 0,
          "none asked");
    mtwnDestroyContext(w.context);
}

static mtwnNode Endless(World* w, mtwnNode parent, double duration)
{
    mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
    group.parent = parent;
    group.autoDuration = false;
    group.timing.duration = duration;
    group.timing.iterations = HUGE_VAL;
    mtwnNode node = 0;
    CHECK(mtwnClip_AddTimeline(w->context, w->clip, &group, &node) == mtwn_success, "endless");
    return node;
}

static void TestOverflow(void)
{
    // Root > a 1 s endless repeat > a 0.25 s endless repeat, a mark in each,
    // a 50 ms loop inside: an hour's sweep makes seven records (the outer
    // iterations, the inner one restarting and iterating, the marks, the
    // loop restarting and iterating), counted, into a queue of four.
    World w = MakeWorld(4);
    mtwnNode outer = Endless(&w, MTWN_ROOT_NODE, 1.0);
    mtwnNode inner = Endless(&w, outer, 0.25);
    mtwnNode outerMark = 0;
    mtwnNode innerMark = 0;
    CHECK(mtwnClip_AddMark(w.context, w.clip, outer, At(0.5), 1, &outerMark) == mtwn_success &&
              mtwnClip_AddMark(w.context, w.clip, inner, At(0.1), 2, &innerMark) == mtwn_success,
          "marks");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.parent = inner;
    track.timing.duration = 0.05;
    track.timing.iterations = HUGE_VAL;
    mtwnNode loop = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &loop) == mtwn_success, "a loop");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    Play(&w, true, 1.0);
    Update(&w, 0.0);
    mtwnEvent e[8];
    uint32_t n = 0;
    uint64_t dropped = 0;
    CHECK(mtwnContext_ReadEvents(w.context, e, 8, &n, &dropped) == mtwn_success && dropped == 0,
          "the starts fit");
    Update(&w, 3600.0);
    CHECK(mtwnContext_GetEventCount(w.context) == 4, "the queue full");
    CHECK(mtwnContext_ReadEvents(w.context, e, 8, &n, &dropped) == mtwn_success && n == 4 &&
              dropped == 3 && mtwnContext_GetEventsDropped(w.context) == 3,
          "three past its capacity: dropped, and reported at the read");
    bool sorted = true;
    for (uint32_t i = 1; i < n; ++i)
    {
        sorted = sorted && e[i - 1].hostTime <= e[i].hostTime;
    }
    CHECK(sorted, "the first four made are kept, sorted");
    CHECK(e[0].kind == mtwn_eventIteration && e[0].node == inner && e[0].count == 14400 &&
              e[1].kind == mtwn_eventMark && e[1].node == outerMark && e[1].count == 3600,
          "the inner repeat's iterations counted four times a second, the outer mark once");
    CHECK(mtwnContext_ReadEvents(w.context, e, 8, &n, &dropped) == mtwn_success && n == 0 &&
              dropped == 0,
          "the drops reported once");
    (void)loop;
    (void)innerMark;
    mtwnDestroyContext(w.context);
}

static void TestIterationStart(void)
{
    // One iteration from half way through: the iteration changes half
    // way, an iteration record, though its count is 1.
    World w = MakeWorld(16);
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.timing.duration = 1.0;
    track.timing.iterationStart = 0.5;
    mtwnNode node = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &node) == mtwn_success, "a track");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    Play(&w, true, 1.0);
    Update(&w, 0.0);
    mtwnEvent e[8];
    (void)Read(&w, e, 8);
    Update(&w, 0.25);
    CHECK(Read(&w, e, 8) == 0, "nothing before its iteration changes");
    Update(&w, 0.75);
    CHECK(Read(&w, e, 8) == 1 && Is(&e[0], mtwn_eventIteration, node, 0.5, false) &&
              e[0].firstIteration == 1.0,
          "its iteration 1 begins half way");
    mtwnDestroyContext(w.context);
}

// The determinism scenario's nesting: a timeline of 1.5 s, 4 iterations
// alternating, and in it one of 0.4 s repeating without end from a
// quarter way. In that, tracks with their iterations at their start and
// end: 0.3 s, 3 iterations, which never ends within the 0.4 s (0, 2);
// 0.2 s, 2 iterations, which ends where it repeats (0, 1); 0.1 s, 2
// iterations, after 0.1 s (0, 1); and of no length, 3 iterations, after
// 0.05 s, in its after phase at its start too (2, 2).
enum
{
    NESTED_TRACKS = 4
};

static const double s_nestedTiming[NESTED_TRACKS][3] = {
    {0.3, 3.0, 0.0}, {0.2, 2.0, 0.0}, {0.1, 2.0, 0.1}, {0.0, 3.0, 0.05}};
static const double s_nestedIterations[NESTED_TRACKS][2] = {{0, 2}, {0, 1}, {0, 1}, {2, 2}};

static void NestedTracks(World* w, mtwnNode tracks[NESTED_TRACKS])
{
    mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
    group.autoDuration = false;
    group.timing.duration = 1.5;
    group.timing.iterations = 4.0;
    group.timing.direction = mtwn_directionAlternate;
    mtwnNode outer = 0;
    CHECK(mtwnClip_AddTimeline(w->context, w->clip, &group, &outer) == mtwn_success, "outer");
    group.parent = outer;
    group.timing.duration = 0.4;
    group.timing.iterations = HUGE_VAL;
    group.timing.direction = mtwn_directionNormal;
    group.timing.iterationStart = 0.25;
    mtwnNode inner = 0;
    CHECK(mtwnClip_AddTimeline(w->context, w->clip, &group, &inner) == mtwn_success, "inner");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.parent = inner;
    track.keyframes = keys;
    track.keyframeCount = 2;
    for (int k = 0; k < NESTED_TRACKS; ++k)
    {
        track.timing.duration = s_nestedTiming[k][0];
        track.timing.iterations = s_nestedTiming[k][1];
        track.timing.delay = s_nestedTiming[k][2];
        CHECK(mtwnClip_AddTrack(w->context, w->clip, &track, &tracks[k]) == mtwn_success,
              "a track");
    }
    CHECK(mtwnClip_Seal(w->context, w->clip) == mtwn_success, "sealed");
}

// A track in a repeating timeline in another: the record of one crossing
// has one iteration, first and last alike. Searched apart, the last can
// land a double before the first, in the iteration before.
static void TestOneCrossingIterations(void)
{
    World w = MakeWorld(64);
    mtwnNode tracks[NESTED_TRACKS];
    NestedTracks(&w, tracks);
    Play(&w, true, 1.0);
    uint32_t ones = 0;
    uint32_t apart = 0;
    for (int frame = 0; frame <= 600; ++frame)
    {
        Update(&w, frame * 0.0113);
        mtwnEvent e[64];
        uint32_t n = Read(&w, e, 64);
        for (uint32_t i = 0; i < n; ++i)
        {
            ones += e[i].count == 1 ? 1u : 0u;
            apart += e[i].count == 1 && e[i].firstIteration != e[i].lastIteration ? 1u : 0u;
        }
    }
    if (apart != 0)
    {
        printf("  %u of %u single crossings with two iterations\n", apart, ones);
    }
    CHECK(ones > 40 && apart == 0, "a single crossing's iterations alike");
    mtwnDestroyContext(w.context);
}

// The iteration a nested track's record of its active start or end should
// have, or -1 for another record.
static double EdgeIteration(const mtwnEvent* e, const mtwnNode tracks[NESTED_TRACKS])
{
    // A start crossed backwards is an end record, an end a start.
    bool start = (e->kind == mtwn_eventStart) != e->backwards;
    bool edge = e->kind == mtwn_eventStart || e->kind == mtwn_eventEnd;
    for (int k = 0; k < NESTED_TRACKS; ++k)
    {
        if (edge && e->node == tracks[k])
        {
            return s_nestedIterations[k][start ? 0 : 1];
        }
    }
    return -1.0;
}

// A start or end record has the node's iteration at its active start or
// end, at every crossing, played in short frames and in frames of 0.7 s,
// which cross each several times. Where the inner timeline repeats, the
// iteration is not looked up on its far side, where an end would have
// the first and a start crossed backwards the second.
static void TestEdgeIterations(void)
{
    static const double frames[2] = {0.0113, 0.7};
    uint32_t edges = 0;
    uint32_t wrong = 0;
    for (int f = 0; f < 2; ++f)
    {
        World w = MakeWorld(64);
        mtwnNode tracks[NESTED_TRACKS];
        NestedTracks(&w, tracks);
        Play(&w, true, 1.0);
        for (double t = 0.0; t <= 6.5; t += frames[f])
        {
            Update(&w, t);
            mtwnEvent e[64];
            uint32_t n = Read(&w, e, 64);
            for (uint32_t i = 0; i < n; ++i)
            {
                double expected = EdgeIteration(&e[i], tracks);
                edges += expected >= 0.0 ? 1u : 0u;
                wrong += expected >= 0.0 &&
                                 (e[i].firstIteration != expected || e[i].lastIteration != expected)
                             ? 1u
                             : 0u;
            }
        }
        mtwnDestroyContext(w.context);
    }
    if (wrong != 0)
    {
        printf("  %u of %u starts and ends in another iteration\n", wrong, edges);
    }
    CHECK(edges > 80 && wrong == 0, "starts and ends in their own iterations");
}

// A timeline of the root's with a track at its start, played in frames
// of 1/64 s, the timeline's delay and length on them; returns the track.
static mtwnNode HeldEdges(World* w, double delay, double iterations)
{
    mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
    group.autoDuration = false;
    group.timing.duration = 0.46875;
    group.timing.iterations = iterations;
    group.timing.delay = delay;
    mtwnNode timeline = 0;
    CHECK(mtwnClip_AddTimeline(w->context, w->clip, &group, &timeline) == mtwn_success,
          "a timeline");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.parent = timeline;
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.timing.duration = 0.25;
    mtwnNode node = 0;
    CHECK(mtwnClip_AddTrack(w->context, w->clip, &track, &node) == mtwn_success, "a track");
    CHECK(mtwnClip_Seal(w->context, w->clip) == mtwn_success, "sealed");
    return node;
}

// The count of a node's records of a kind and way over frames of 1/64 s.
static uint64_t CountOverFrames(World* w, mtwnNode node, mtwnEventKind kind, bool backwards,
                                int frames)
{
    uint64_t n = 0;
    for (int f = 0; f <= frames; ++f)
    {
        Update(w, f / 64.0);
        mtwnEvent e[16];
        uint32_t read = Read(w, e, 16);
        for (uint32_t i = 0; i < read; ++i)
        {
            n += e[i].node == node && e[i].kind == kind && e[i].backwards == backwards ? e[i].count
                                                                                       : 0u;
        }
    }
    return n;
}

// A frame ending exactly where a held time starts to move crosses what
// lies at the held time: a track at the start of a timeline delayed by
// 0.25 s starts in the frame landing on 0.25 s; played backwards from
// 2.5 s, a timeline held after its end at 1.40625 s ends, backwards, in
// the frame landing there. Both were lost (found playing clips in two
// cuts of time).
static void TestHoldEdges(void)
{
    World w = MakeWorld(16);
    mtwnNode track = HeldEdges(&w, 0.25, 1.0);
    Play(&w, true, 1.0);
    CHECK(CountOverFrames(&w, track, mtwn_eventStart, false, 32) == 1,
          "the track starts as the timeline's delay ends");
    mtwnDestroyContext(w.context);
    w = MakeWorld(16);
    (void)HeldEdges(&w, 0.0, 3.0);
    mtwnPlayerId player = Play(&w, true, -1.0);
    CHECK(mtwnClipPlayer_Seek(w.context, player, 2.5) == mtwn_success, "sought");
    // The timeline is node 2; its end crossed backwards records a start.
    CHECK(CountOverFrames(&w, 2, mtwn_eventStart, true, 80) == 1,
          "the timeline's end crossed backwards where it was held");
    mtwnDestroyContext(w.context);
}

static void TestSharedRecords(void)
{
    // Two tracks in a row of one timing: the sweep gives the second the
    // first's records. Each has its own start, iterations and end, the
    // same but for the node.
    World w = MakeWorld(64);
    mtwnNode first = AddTrack(&w, 0.5, 1.0, 3.0);
    mtwnNode second = AddTrack(&w, 0.5, 1.0, 3.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    Play(&w, true, 1.0);
    mtwnEvent all[64];
    uint32_t total = 0;
    for (int f = 0; f <= 40; ++f)
    {
        Update(&w, f * 0.1);
        total += Read(&w, all + total, 64 - total);
    }
    mtwnEvent a[16];
    mtwnEvent b[16];
    uint32_t na = 0;
    uint32_t nb = 0;
    for (uint32_t i = 0; i < total; ++i)
    {
        if (all[i].node == first && na < 16)
        {
            a[na++] = all[i];
        }
        else if (all[i].node == second && nb < 16)
        {
            b[nb++] = all[i];
        }
    }
    bool same = na == nb && na >= 4;
    for (uint32_t i = 0; same && i < na; ++i)
    {
        same = a[i].kind == b[i].kind && a[i].clipTime == b[i].clipTime &&
               a[i].count == b[i].count && a[i].firstIteration == b[i].firstIteration &&
               a[i].lastIteration == b[i].lastIteration;
    }
    CHECK(same, "each track its own records, the same but for the node");
    CHECK(na >= 1 && a[0].kind == mtwn_eventStart && a[na - 1].kind == mtwn_eventEnd,
          "from its start to its end");
    mtwnDestroyContext(w.context);
}

static void TestSettledBoundary(void)
{
    // A repeating track's time ending on, and turning at, an iteration's
    // start: its iteration is the same at both ends of each sweep, yet the
    // start is reached, so the count runs and the iteration is recorded.
    World w = MakeWorld(16);
    mtwnNode track = AddTrack(&w, 0.0, 1.0, 3.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, true, 1.0);
    CHECK(mtwnClipPlayer_Pause(w.context, p) == mtwn_success, "paused");
    Update(&w, 0.5);
    mtwnEvent e[8];
    (void)Read(&w, e, 8);
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 1.5) == mtwn_success, "a sweep to 1.5");
    (void)Read(&w, e, 8);
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 1.0) == mtwn_success, "back to 1");
    CHECK(Read(&w, e, 8) == 1 && e[0].kind == mtwn_eventIteration && e[0].node == track &&
              e[0].backwards && e[0].clipTime == 1.0 && e[0].firstIteration == 1.0,
          "the iteration's start reached backwards");
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 1.25) == mtwn_success, "turned to 1.25");
    CHECK(Read(&w, e, 8) == 1 && e[0].kind == mtwn_eventIteration && e[0].node == track &&
              !e[0].backwards && e[0].clipTime == 1.0,
          "turning there takes the start again");
    mtwnDestroyContext(w.context);
}

// Counts the records of a kind for a node in a batch.
static uint32_t CountKind(const mtwnEvent* e, uint32_t n, mtwnEventKind kind, mtwnNode node)
{
    uint32_t count = 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        count += e[i].kind == kind && e[i].node == node ? 1u : 0u;
    }
    return count;
}

static void TestSettledReversedParent(void)
{
    // A track repeating three times in a timeline played backwards: the
    // parent's child time falls as the player's rises, so the track moves
    // backwards through its iterations. A sweep inside an iteration is
    // settled; one that reaches an iteration's start is not.
    World w = MakeWorld(16);
    mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
    group.autoDuration = true;
    group.timing.playbackRate = -1.0;
    group.timing.fill = mtwn_fillBoth;
    mtwnNode timeline = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &group, &timeline) == mtwn_success, "a timeline");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[1].value.x = 1.0f;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef def = mtwnDefaultClipTrackDef();
    def.parent = timeline;
    def.keyframes = keys;
    def.keyframeCount = 2;
    def.timing.duration = 1.0;
    def.timing.iterations = 3.0;
    mtwnNode track = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &def, &track) == mtwn_success, "a track");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, true, 1.0);
    CHECK(mtwnClipPlayer_Pause(w.context, p) == mtwn_success, "paused");
    Update(&w, 0.5);
    mtwnEvent e[8];
    CHECK(mtwnClipPlayer_Seek(w.context, p, 0.5) == mtwn_success, "at 0.5");
    (void)Read(&w, e, 8);
    // Child time 2.5 to 2.1: inside the third iteration.
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 0.9) == mtwn_success, "a sweep to 0.9");
    uint32_t n = Read(&w, e, 8);
    CHECK(CountKind(e, n, mtwn_eventIteration, track) == 0, "settled inside an iteration");
    // Child time 2.1 to 2.0: the third iteration's start, reached.
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 1.0) == mtwn_success, "a sweep to 1");
    n = Read(&w, e, 8);
    CHECK(CountKind(e, n, mtwn_eventIteration, track) == 1, "the iteration's start reached");
    // On from it the same way: not reached again.
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 1.25) == mtwn_success, "a sweep to 1.25");
    n = Read(&w, e, 8);
    CHECK(CountKind(e, n, mtwn_eventIteration, track) == 0, "not again from it");
    // A seek landing exactly on a boundary (child time 1), then a sweep
    // on: the boundary is where it starts, not crossed; turning back to it
    // reaches it.
    CHECK(mtwnClipPlayer_Seek(w.context, p, 2.0) == mtwn_success, "at 2");
    (void)Read(&w, e, 8);
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 2.4) == mtwn_success, "a sweep to 2.4");
    n = Read(&w, e, 8);
    CHECK(CountKind(e, n, mtwn_eventIteration, track) == 0, "a seek's boundary not crossed");
    CHECK(mtwnClipPlayer_Sweep(w.context, p, 2.0) == mtwn_success, "back to 2");
    n = Read(&w, e, 8);
    CHECK(CountKind(e, n, mtwn_eventIteration, track) == 1, "turning back to it, reached");
    mtwnDestroyContext(w.context);
}

static void TestBoundaryPlay(void)
{
    // From a random clip that once lost a record: a timeline sized by its
    // track, three iterations after a delay, the track's end its
    // iteration's end. A player running backwards starts at the clip's
    // end, where the timeline's overall progress rounds to 3 while still
    // active: its iteration reads 3 at child time 0, yet the place is the
    // third iteration's end, where the track ends. Its end is passed,
    // backwards: a start record.
    World w = MakeWorld(16);
    mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
    group.position = At(0.30538823604583737);
    group.autoDuration = true;
    group.timing.delay = 0.19598060846328735;
    group.timing.iterations = 3.0;
    group.timing.fill = mtwn_fillBoth;
    mtwnNode timeline = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &group, &timeline) == mtwn_success, "a timeline");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.parent = timeline;
    track.position = At(0.51963862180709841);
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.timing.duration = 0.64215481877326963;
    track.timing.iterations = 3.0;
    track.timing.direction = mtwn_directionAlternateReverse;
    track.timing.fill = mtwn_fillBackwards;
    mtwnNode node = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &node) == mtwn_success, "a track");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    // Played at a host time of 10.192 s, as the random clip was: the play
    // resolves its start time there, and its first time lands one ulp
    // short of the clip's end.
    mtwnBinding binding = mtwnMakeBinding(0, w.target);
    mtwnClipPlayerDef def = mtwnDefaultClipPlayerDef();
    def.clip = w.clip;
    def.bindings = &binding;
    def.bindingCount = 1;
    def.keep = true;
    def.play = false;
    def.rate = -1.6416786193847657;
    mtwnPlayerId p = {0, 0};
    CHECK(mtwnCreateClipPlayer(w.context, &def, &p) == mtwn_success, "a player");
    Update(&w, 10.179);
    CHECK(mtwnClipPlayer_Play(w.context, p) == mtwn_success, "played from its start, so its end");
    Update(&w, 10.192);
    mtwnEvent e[8];
    uint32_t n = Read(&w, e, 8);
    bool started = false;
    for (uint32_t i = 0; i < n; ++i)
    {
        started = started || (e[i].kind == mtwn_eventStart && e[i].node == node && e[i].backwards);
    }
    CHECK(started, "the track's end passed backwards at the boundary");
    mtwnDestroyContext(w.context);
}

static void TestOrder(void)
{
    World w = MakeWorld(16);
    mtwnNode mark = 0;
    AddTrack(&w, 0.0, 4.0, 1.0);
    CHECK(mtwnClip_AddMark(w.context, w.clip, MTWN_ROOT_NODE, At(2.0), 1, &mark) == mtwn_success,
          "a mark at 2");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId slow = Play(&w, true, 1.0);
    mtwnPlayerId fast = Play(&w, true, 2.0);
    Update(&w, 0.0);
    mtwnEvent e[16];
    Read(&w, e, 16);
    Update(&w, 3.0);
    uint32_t n = Read(&w, e, 16);
    CHECK(n >= 2 && e[0].kind == mtwn_eventMark && e[0].player.index1 == fast.index1 &&
              fabs(e[0].hostTime - 1.0) <= 1e-9 && e[1].kind == mtwn_eventMark &&
              e[1].player.index1 == slow.index1,
          "by time across players: the faster one's mark first");
    mtwnDestroyContext(w.context);
}

// One clip played to the same time by three paths of frames: each
// record's time may be another double where its count flips
//  but lies within 1e-9 s of the others', and two boundaries
// 1e-12 s apart, thousands of doubles, keep their order.
static void TestPaths(void)
{
    double ends[3] = {0.0, 0.0, 0.0};
    double starts[3] = {0.0, 0.0, 0.0};
    bool ordered = true;
    for (int path = 0; path < 3; ++path)
    {
        World w = MakeWorld(64);
        // The later boundary's track first, so its record is made first
        // and only the order by time puts the earlier one ahead.
        mtwnNode second = AddTrack(&w, 1.0 + 1e-12, 0.5, 1.0);
        mtwnNode first = AddTrack(&w, 0.0, 1.0, 1.0);
        CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
        mtwnPlayerId p = Play(&w, true, 1.0);
        mtwnEvent all[64];
        uint32_t n = 0;
        if (path == 0)
        {
            // Played in steps of 16 ms.
            for (int f = 0; f <= 125; ++f)
            {
                Update(&w, f * 0.016);
                n += Read(&w, all + n, 64 - n);
            }
        }
        else if (path == 1)
        {
            // Two updates: the whole time in one sweep.
            Update(&w, 0.0);
            Update(&w, 2.0);
            n = Read(&w, all, 64);
        }
        else
        {
            // Scrubbed by uneven sweeps.
            Update(&w, 0.0);
            CHECK(mtwnClipPlayer_Pause(w.context, p) == mtwn_success, "paused");
            const double to[4] = {0.37, 0.999999999999, 1.3, 2.0};
            for (int k = 0; k < 4; ++k)
            {
                CHECK(mtwnClipPlayer_Sweep(w.context, p, to[k]) == mtwn_success, "a sweep");
                n += Read(&w, all + n, 64 - n);
            }
        }
        int end = -1;
        int start = -1;
        for (uint32_t i = 0; i < n; ++i)
        {
            end = all[i].kind == mtwn_eventEnd && all[i].node == first ? (int)i : end;
            start = all[i].kind == mtwn_eventStart && all[i].node == second ? (int)i : start;
        }
        CHECK(end >= 0 && start >= 0, "both records made");
        if (end >= 0 && start >= 0)
        {
            ordered = ordered && end < start;
            ends[path] = all[end].clipTime;
            starts[path] = all[start].clipTime;
        }
        mtwnDestroyContext(w.context);
    }
    CHECK(ordered, "boundaries 1e-12 s apart keep their order on every path");
    bool near = true;
    for (int path = 1; path < 3; ++path)
    {
        near = near && fabs(ends[path] - ends[0]) <= 1e-9 && fabs(starts[path] - starts[0]) <= 1e-9;
    }
    CHECK(near, "a record's time within 1e-9 s whatever the path");
}

// A timeline eased by steps that jump at their start: from its first
// instant its child time is a quarter in, so a mark before it is never
// crossed, and one at 0.3 is when the second step lands on a half (a
// timeline's iteration starts in its active phase, not its before one).
static void TestJumpStartMarks(void)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
    CHECK(mtwnMakeStepsEasing(4, mtwn_jumpStart, &group.timing.easing) == mtwn_success, "steps");
    group.timing.duration = 1.0;
    mtwnNode timeline = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &group, &timeline) == mtwn_success, "a timeline");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[1].value.x = 1.0f;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.timing.duration = 1.0;
    track.parent = timeline;
    mtwnNode node = 0;
    mtwnNode before = 0;
    mtwnNode after = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &node) == mtwn_success &&
              mtwnClip_AddMark(w.context, w.clip, timeline, At(0.1), 1, &before) == mtwn_success &&
              mtwnClip_AddMark(w.context, w.clip, timeline, At(0.3), 2, &after) == mtwn_success &&
              mtwnClip_Seal(w.context, w.clip) == mtwn_success,
          "two marks");
    (void)Play(&w, true, 1.0);
    Update(&w, 0.0);
    Update(&w, 0.7);
    mtwnEvent events[16];
    uint32_t n = Read(&w, events, 16);
    int marks = 0;
    bool early = false;
    for (uint32_t i = 0; i < n; ++i)
    {
        marks += events[i].kind == mtwn_eventMark;
        early = early || (events[i].kind == mtwn_eventMark && events[i].node == before);
        if (events[i].kind == mtwn_eventMark && events[i].node == after)
        {
            CHECK(fabs(events[i].clipTime - 0.25) <= 1e-9, "the mark at 0.3 as the step lands");
        }
    }
    CHECK(marks == 1 && !early, "the mark before the first step never crossed");
    mtwnDestroyContext(w.context);
}

// A player finished by reduced motion with a rate change pending, then
// reversed: no time ran for it since, so its run starts at the update
// after the reversal, not at the one it finished in.
static void TestReverseAfterReducedFinish(void)
{
    World w = MakeWorld(64);
    (void)AddTrack(&w, 0.0, 1.0, 1.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId p = Play(&w, true, 1.0);
    mtwnEvent e[16];
    Update(&w, 0.0);
    Update(&w, 0.1);
    mtwnContext_EnableReducedMotion(w.context, true);
    CHECK(mtwnClipPlayer_SetRate(w.context, p, 1.5) == mtwn_success &&
              mtwnContext_IsReducedMotionEnabled(w.context),
          "a rate pending, reduced motion");
    Update(&w, 0.25);
    (void)Read(&w, e, 16);
    mtwnContext_EnableReducedMotion(w.context, false);
    CHECK(!mtwnContext_IsReducedMotionEnabled(w.context) &&
              mtwnClipPlayer_Reverse(w.context, p) == mtwn_success,
          "reversed");
    Update(&w, 0.5);
    CHECK(Read(&w, e, 16) == 2 && Is(&e[0], mtwn_eventStart, MTWN_ROOT_NODE, 0.5, true),
          "the reversed run starts at the update after it");
    mtwnDestroyContext(w.context);
}

// A timeline of duration 0 holds its children's time at 0: a timeline
// placed later in it never starts, nor does a track in that one.
static void TestUnderAZeroTimeline(void)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef outer = mtwnDefaultClipTimelineDef();
    outer.parent = MTWN_ROOT_NODE;
    outer.position = At(0.1);
    outer.autoDuration = false;
    outer.timing.duration = 0.0;
    mtwnNode zero = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &outer, &zero) == mtwn_success, "a timeline");
    mtwnClipTimelineDef inner = mtwnDefaultClipTimelineDef();
    inner.parent = zero;
    inner.position = At(0.2);
    inner.autoDuration = false;
    inner.timing.duration = 1.0;
    mtwnNode later = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &inner, &later) == mtwn_success, "another");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[1].value.x = 1.0f;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.parent = later;
    track.position = At(0.1);
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.timing.duration = 0.5;
    mtwnNode held = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &held) == mtwn_success, "a track in it");
    (void)AddTrack(&w, 0.0, 2.0, 1.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    (void)Play(&w, false, 1.0);
    uint32_t found = 0;
    for (int k = 0; k <= 6; ++k)
    {
        Update(&w, 0.5 * k);
        mtwnEvent e[16];
        uint32_t n = Read(&w, e, 16);
        for (uint32_t i = 0; i < n; ++i)
        {
            found += e[i].node == later || e[i].node == held ? 1u : 0u;
        }
    }
    CHECK(found == 0, "no record of what lies past a zero timeline's time");
    mtwnDestroyContext(w.context);
}

// An endless timeline from 0.25, a track and a mark at its start: all
// three are crossed there.
static void TestEndlessTimelineStart(void)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef endless = mtwnDefaultClipTimelineDef();
    endless.parent = MTWN_ROOT_NODE;
    endless.position = At(0.25);
    endless.autoDuration = false;
    endless.timing.duration = HUGE_VAL;
    mtwnNode timeline = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &endless, &timeline) == mtwn_success,
          "an endless timeline");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[1].value.x = 1.0f;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.parent = timeline;
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.timing.duration = 0.5;
    mtwnNode inner = 0;
    mtwnNode mark = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &inner) == mtwn_success &&
              mtwnClip_AddMark(w.context, w.clip, timeline, At(0.0), 3, &mark) == mtwn_success &&
              mtwnClip_Seal(w.context, w.clip) == mtwn_success,
          "a track and a mark at its start");
    (void)Play(&w, true, 1.0);
    Update(&w, 0.0);
    mtwnEvent e[16];
    (void)Read(&w, e, 16);
    Update(&w, 0.5);
    uint32_t n = Read(&w, e, 16);
    uint32_t found = 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        found += Is(&e[i], mtwn_eventStart, timeline, 0.25, false) ? 1u : 0u;
        found += Is(&e[i], mtwn_eventStart, inner, 0.25, false) ? 1u : 0u;
        found += Is(&e[i], mtwn_eventMark, mark, 0.25, false) && e[i].key == 3 ? 1u : 0u;
    }
    CHECK(found == 3, "the timeline's start, the track's and the mark, at 0.25");
    mtwnDestroyContext(w.context);
}

// Zero timelines nested three deep, the innermost placed past its
// parent's time: a mark at its start is never crossed.
static void TestUnderZeroTimelines(void)
{
    World w = MakeWorld(64);
    const double at[3] = {0.1, 0.02, 0.25};
    mtwnNode parent = MTWN_ROOT_NODE;
    for (int depth = 0; depth < 3; ++depth)
    {
        mtwnClipTimelineDef zero = mtwnDefaultClipTimelineDef();
        zero.parent = parent;
        zero.position = At(at[depth]);
        zero.autoDuration = false;
        zero.timing.duration = 0.0;
        CHECK(mtwnClip_AddTimeline(w.context, w.clip, &zero, &parent) == mtwn_success,
              "a zero timeline");
    }
    mtwnNode mark = 0;
    CHECK(mtwnClip_AddMark(w.context, w.clip, parent, At(0.0), 5, &mark) == mtwn_success,
          "a mark at the innermost's start");
    (void)AddTrack(&w, 0.0, 2.0, 1.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    (void)Play(&w, false, 1.0);
    uint32_t found = 0;
    for (int k = 0; k <= 6; ++k)
    {
        Update(&w, 0.5 * k);
        mtwnEvent e[16];
        uint32_t n = Read(&w, e, 16);
        for (uint32_t i = 0; i < n; ++i)
        {
            found += e[i].node == mark ? 1u : 0u;
        }
    }
    CHECK(found == 0, "no record of a mark past the zero timelines' time");
    mtwnDestroyContext(w.context);
}

// A mark in a zero timeline of two iterations, crossed going forwards:
// all its iterations pass at once, so the mark is in the last.
static void TestZeroTimelineIteration(void)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef zero = mtwnDefaultClipTimelineDef();
    zero.parent = MTWN_ROOT_NODE;
    zero.position = At(0.1);
    zero.autoDuration = false;
    zero.timing.duration = 0.0;
    zero.timing.iterations = 2.0;
    mtwnNode timeline = 0;
    mtwnNode mark = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &zero, &timeline) == mtwn_success &&
              mtwnClip_AddMark(w.context, w.clip, timeline, At(0.0), 4, &mark) == mtwn_success,
          "a zero timeline of two iterations, a mark in it");
    (void)AddTrack(&w, 0.0, 1.0, 1.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    (void)Play(&w, false, 1.0);
    Update(&w, 0.0);
    mtwnEvent e[16];
    (void)Read(&w, e, 16);
    Update(&w, 0.5);
    uint32_t n = Read(&w, e, 16);
    uint32_t found = 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        found += Is(&e[i], mtwn_eventMark, mark, 0.1, false) && e[i].firstIteration == 1.0 &&
                         e[i].lastIteration == 1.0
                     ? 1u
                     : 0u;
    }
    CHECK(found == 1, "the mark at 0.1, in the last iteration");
    mtwnDestroyContext(w.context);
}

// A timeline of no iterations, running reversed, holds its child time at
// its duration: a mark there is crossed with it, a track that ended
// earlier is not.
static void TestHeldReversedTimeline(void)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef held = mtwnDefaultClipTimelineDef();
    held.parent = MTWN_ROOT_NODE;
    held.position = At(0.125);
    held.autoDuration = false;
    held.timing.duration = 0.25;
    held.timing.iterations = 0.0;
    held.timing.direction = mtwn_directionAlternateReverse;
    held.timing.fill = mtwn_fillBackwards;
    mtwnNode timeline = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &held, &timeline) == mtwn_success,
          "a reversed timeline of no iterations");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[1].value.x = 1.0f;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.parent = timeline;
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.timing.duration = 0.0;
    track.timing.delay = 0.125;
    track.timing.fill = mtwn_fillBoth;
    mtwnNode ended = 0;
    mtwnNode mark = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &ended) == mtwn_success &&
              mtwnClip_AddMark(w.context, w.clip, timeline, At(0.25), 4, &mark) == mtwn_success &&
              mtwnClip_Seal(w.context, w.clip) == mtwn_success,
          "a track ended before its time, a mark at it");
    (void)Play(&w, true, 1.0);
    Update(&w, 0.0);
    mtwnEvent e[16];
    (void)Read(&w, e, 16);
    Update(&w, 0.5);
    uint32_t n = Read(&w, e, 16);
    uint32_t marks = 0;
    uint32_t tracks = 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        marks += Is(&e[i], mtwn_eventMark, mark, 0.125, false) ? 1u : 0u;
        tracks += e[i].node == ended ? 1u : 0u;
    }
    CHECK(marks == 1 && tracks == 0, "the mark crossed at 0.125, the track not at all");
    mtwnDestroyContext(w.context);
}

// A reversed timeline whose iterations repeat the shape of a step that
// jumps at its start, its progress eased inside an iteration as the
// timing model eases it: the track at its start records its end at each
// of the timeline's iteration starts and nothing else.
static void TestReflectedJumpStart(void)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef stepped = mtwnDefaultClipTimelineDef();
    stepped.parent = MTWN_ROOT_NODE;
    stepped.position = At(0.25);
    stepped.autoDuration = false;
    stepped.timing.duration = 0.25;
    stepped.timing.iterations = 3.0;
    stepped.timing.direction = mtwn_directionReverse;
    stepped.timing.fill = mtwn_fillBackwards;
    stepped.timing.alternateEasing = mtwn_alternateRepeatsShape;
    CHECK(mtwnMakeStepsEasing(1, mtwn_jumpStart, &stepped.timing.easing) == mtwn_success, "a step");
    mtwnNode timeline = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &stepped, &timeline) == mtwn_success,
          "a reversed stepped timeline");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[1].value.x = 1.0f;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.parent = timeline;
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.timing.duration = 0.25;
    mtwnNode inner = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &inner) == mtwn_success &&
              mtwnClip_Seal(w.context, w.clip) == mtwn_success,
          "a track at its start");
    (void)Play(&w, true, 1.0);
    uint32_t ends = 0;
    uint32_t others = 0;
    for (int k = 0; k <= 12; ++k)
    {
        Update(&w, 0.125 * k);
        mtwnEvent e[16];
        uint32_t n = Read(&w, e, 16);
        for (uint32_t i = 0; i < n; ++i)
        {
            if (e[i].node != inner)
            {
                continue;
            }
            bool end = e[i].kind == mtwn_eventEnd && e[i].hostTime == e[i].clipTime &&
                       (e[i].hostTime == 0.25 || e[i].hostTime == 0.5 || e[i].hostTime == 0.75);
            ends += end ? 1u : 0u;
            others += end ? 0u : 1u;
        }
    }
    CHECK(ends == 3 && others == 0, "the track's ends at 0.25, 0.5 and 0.75, nothing else");
    mtwnDestroyContext(w.context);
}

// An endless timeline of no iterations holds its children at 0, as the
// values do: a mark at its start is crossed once, when it is reached.
static void TestEndlessNoIterations(void)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef endless = mtwnDefaultClipTimelineDef();
    endless.parent = MTWN_ROOT_NODE;
    endless.position = At(0.25);
    endless.autoDuration = false;
    endless.timing.duration = HUGE_VAL;
    endless.timing.iterations = 0.0;
    endless.timing.fill = mtwn_fillForwards;
    mtwnNode timeline = 0;
    mtwnNode mark = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &endless, &timeline) == mtwn_success &&
              mtwnClip_AddMark(w.context, w.clip, timeline, At(0.0), 3, &mark) == mtwn_success,
          "an endless timeline of no iterations, a mark at its start");
    (void)AddTrack(&w, 0.0, 1.0, 1.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    (void)Play(&w, false, 1.0);
    uint32_t found = 0;
    for (int k = 0; k <= 4; ++k)
    {
        Update(&w, 0.125 * k);
        mtwnEvent e[16];
        uint32_t n = Read(&w, e, 16);
        for (uint32_t i = 0; i < n; ++i)
        {
            found += e[i].node == mark && e[i].hostTime == 0.25 ? 1u : 0u;
        }
    }
    CHECK(found == 1, "the mark once, at 0.25");
    mtwnDestroyContext(w.context);
}

// A reversed endless timeline holds its children at infinity, of one
// iteration or none: an endless child there is active, its end at no
// time, and a track in it lies past its end, filling it. Nothing in them
// is crossed, at infinity from the start.
static void TestUnderReversedEndless(void)
{
    for (int none = 0; none < 2; ++none)
    {
        World w = MakeWorld(64);
        mtwnClipTimelineDef outer = mtwnDefaultClipTimelineDef();
        outer.parent = MTWN_ROOT_NODE;
        outer.autoDuration = false;
        outer.timing.duration = HUGE_VAL;
        outer.timing.iterations = none ? 0.0 : 1.0;
        outer.timing.direction = none ? mtwn_directionAlternateReverse : mtwn_directionReverse;
        outer.timing.fill = mtwn_fillBoth;
        mtwnClipTimelineDef inner = outer;
        inner.timing.iterations = 2.0;
        inner.timing.iterationStart = 0.25;
        inner.timing.direction = mtwn_directionAlternate;
        mtwnNode a = 0;
        mtwnNode b = 0;
        CHECK(mtwnClip_AddTimeline(w.context, w.clip, &outer, &a) == mtwn_success,
              "a reversed one");
        inner.parent = a;
        CHECK(mtwnClip_AddTimeline(w.context, w.clip, &inner, &b) == mtwn_success,
              "an endless one in it");
        mtwnKeyframe keys[2];
        memset(keys, 0, sizeof keys);
        keys[1].offset = 1.0;
        keys[1].value.x = 1.0f;
        keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
        mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
        track.parent = b;
        track.keyframes = keys;
        track.keyframeCount = 2;
        track.timing.duration = 0.5;
        track.timing.fill = mtwn_fillForwards;
        mtwnNode t = 0;
        CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &t) == mtwn_success, "a track");
        CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
        (void)Play(&w, false, 1.0);
        uint32_t inside = 0;
        for (int k = 0; k <= 4; ++k)
        {
            Update(&w, 0.125 * k);
            mtwnEvent e[16];
            uint32_t n = Read(&w, e, 16);
            for (uint32_t i = 0; i < n; ++i)
            {
                inside += e[i].node == b || e[i].node == t ? 1u : 0u;
            }
        }
        mtwnVec4 value = {0};
        CHECK(mtwnTarget_GetValue(w.context, w.target, &value) == mtwn_success, "a value");
        CHECK(inside == 0, "nothing at infinity crossed");
        CHECK(value.x == 1.0f, "the track filled at its end");
        mtwnDestroyContext(w.context);
    }
}

// A reversed timeline of no iterations, played back over its point from
// past it: its children hold their time either side, but the point lies
// inside the sweep, not at an end, so the timeline is crossed.
static void TestPointPassedBack(void)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef point = mtwnDefaultClipTimelineDef();
    point.parent = MTWN_ROOT_NODE;
    point.autoDuration = false;
    point.timing.duration = 0.375;
    point.timing.iterations = 0.0;
    point.timing.direction = mtwn_directionReverse;
    point.timing.fill = mtwn_fillForwards;
    mtwnNode timeline = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &point, &timeline) == mtwn_success,
          "a timeline of no iterations");
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[1].value.x = 1.0f;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef inner = mtwnDefaultClipTrackDef();
    inner.parent = timeline;
    inner.keyframes = keys;
    inner.keyframeCount = 2;
    inner.timing.duration = 0.5;
    inner.timing.iterations = 0.0;
    inner.timing.fill = mtwn_fillForwards;
    mtwnNode track = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &inner, &track) == mtwn_success,
          "a track of no iterations");
    mtwnNode mark = 0;
    CHECK(mtwnClip_AddMark(w.context, w.clip, timeline, At(0.125), 7, &mark) == mtwn_success,
          "a mark");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId player = Play(&w, true, 1.0);
    Update(&w, 0.125);
    CHECK(mtwnClipPlayer_Reverse(w.context, player) == mtwn_success, "reversed");
    Update(&w, 0.1875);
    CHECK(mtwnClipPlayer_SetRate(w.context, player, 1.0) == mtwn_success, "forwards");
    Update(&w, 0.5);
    CHECK(mtwnClipPlayer_Reverse(w.context, player) == mtwn_success, "reversed");
    Update(&w, 0.875);
    CHECK(mtwnClipPlayer_Reverse(w.context, player) == mtwn_success, "reversed");
    Update(&w, 1.125);
    CHECK(mtwnClipPlayer_SetRate(w.context, player, -0.5) == mtwn_success, "going back");
    Update(&w, 1.375);
    CHECK(mtwnClipPlayer_Seek(w.context, player, 0.125) == mtwn_success, "past the point");
    Update(&w, 1.4375);
    mtwnEvent e[32];
    uint32_t n = Read(&w, e, 32);
    // The seek record says which way the player ran: back at -0.5.
    uint32_t back = 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        back += e[i].kind == mtwn_eventSeek && e[i].backwards ? 1u : 0u;
    }
    CHECK(back == 1, "a seek going back, backwards");
    // Going back from past the point, over it, inside one update.
    CHECK(mtwnClipPlayer_SetRate(w.context, player, 0.0) == mtwn_success, "held");
    Update(&w, 1.6875);
    n = Read(&w, e, 32);
    uint32_t crossed = 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        crossed += e[i].node == timeline && e[i].backwards ? 1u : 0u;
    }
    CHECK(crossed == 2, "the timeline's end and start, crossed back");
    // Held, a rate of 0 goes neither way: its seek is not backwards.
    CHECK(mtwnClipPlayer_Seek(w.context, player, 0.5) == mtwn_success, "sought, held");
    n = Read(&w, e, 32);
    CHECK(n == 1 && Is(&e[0], mtwn_eventSeek, MTWN_ROOT_NODE, 1.6875, false),
          "a held seek, not backwards");
    mtwnDestroyContext(w.context);
}

// A player sought past its end is finished and held there. Given half the
// rate it stays there, crossing nothing; given -0.5 at 0.5 s it runs back
// from there at once, its start time 0.5 + 1.125 / 0.5 = 2.75 s, so its
// records carry the host time it crosses the ends at, 2.75 - 0.75 / 0.5 =
// 1.25 s, not the update's.
static void TestHeldAfterSeek(void)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef thrice = mtwnDefaultClipTimelineDef();
    thrice.parent = MTWN_ROOT_NODE;
    thrice.autoDuration = false;
    thrice.timing.duration = 0.25;
    thrice.timing.iterations = 3.0;
    thrice.timing.iterationStart = 0.75;
    thrice.timing.direction = mtwn_directionAlternateReverse;
    mtwnNode timeline = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &thrice, &timeline) == mtwn_success,
          "a timeline");
    (void)AddTrack(&w, 0.0, 0.25, 1.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId player = Play(&w, true, 1.0);
    Update(&w, 0.125);
    Update(&w, 0.1875);
    CHECK(mtwnClipPlayer_Seek(w.context, player, 1.125) == mtwn_success, "past the end");
    Update(&w, 0.25);
    mtwnEvent e[16];
    (void)Read(&w, e, 16);
    CHECK(mtwnClipPlayer_SetRate(w.context, player, 0.5) == mtwn_success, "half the rate");
    Update(&w, 0.5);
    CHECK(Read(&w, e, 16) == 0, "still finished past its end, nothing crossed");
    CHECK(mtwnClipPlayer_SetRate(w.context, player, -0.5) == mtwn_success, "going back");
    Update(&w, 1.5);
    uint32_t n = Read(&w, e, 16);
    uint32_t atCrossing = 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        atCrossing += e[i].hostTime == 1.25 && e[i].backwards ? 1u : 0u;
    }
    CHECK(n == 2 && atCrossing == n, "the root's and the timeline's ends, back at 1.25 s");
    mtwnDestroyContext(w.context);
}

// A play at 0 is no rewind: a player paused at its start and played again
// records its start once.
static void TestPlayAtStart(void)
{
    World w = MakeWorld(64);
    (void)AddTrack(&w, 0.0, 1.0, 1.0);
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnPlayerId player = Play(&w, true, 1.0);
    Update(&w, 0.0);
    CHECK(mtwnClipPlayer_Pause(w.context, player) == mtwn_success, "paused at 0");
    Update(&w, 0.25);
    CHECK(mtwnClipPlayer_Play(w.context, player) == mtwn_success, "played at 0");
    Update(&w, 0.5);
    mtwnEvent e[16];
    uint32_t n = Read(&w, e, 16);
    uint32_t starts = 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        starts += e[i].node == MTWN_ROOT_NODE && e[i].kind == mtwn_eventStart ? 1u : 0u;
    }
    CHECK(starts == 1, "the start once");
    mtwnDestroyContext(w.context);
}

// Where EasedMarks puts its frames before the one past the end.
typedef enum EasedFrames
{
    // None.
    s_noFrames,
    // One every nanosecond over the timeline's last 200 ns.
    s_lastFrames,
    // One every nanosecond over its first 200 ns.
    s_firstFrames,
} EasedFrames;

// The forward and backward crossings of a mark at a time of a timeline of
// 1 s with the easing, played once forwards: with the frames, then one
// past its end.
static void EasedMarks(const mtwnEasing* easing, double mark, EasedFrames where, uint64_t* forwards,
                       uint64_t* backwards)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef def = mtwnDefaultClipTimelineDef();
    def.autoDuration = false;
    def.timing.duration = 1.0;
    def.timing.easing = *easing;
    mtwnNode timeline = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &def, &timeline) == mtwn_success, "a timeline");
    mtwnNode node = 0;
    CHECK(mtwnClip_AddMark(w.context, w.clip, timeline, At(mark), 7, &node) == mtwn_success,
          "a mark");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    mtwnClipPlayerDef play = mtwnDefaultClipPlayerDef();
    play.clip = w.clip;
    play.keep = true;
    mtwnPlayerId player = {0, 0};
    CHECK(mtwnCreateClipPlayer(w.context, &play, &player) == mtwn_success, "a player");
    // The first update starts the player; the frames follow, then the end.
    const uint64_t start = 1000000000u;
    uint64_t frames[202];
    uint32_t count = 0;
    frames[count++] = start;
    uint64_t first = where == s_firstFrames ? 1u : 999999800u;
    for (uint64_t k = first; where != s_noFrames && k < first + 200u; ++k)
    {
        frames[count++] = start + k;
    }
    frames[count++] = 3 * start;
    *forwards = *backwards = 0;
    for (uint32_t f = 0; f < count; ++f)
    {
        CHECK(mtwnContext_Update(w.context, frames[f], NULL, 0, NULL) == mtwn_success, "updated");
        mtwnEvent e[64];
        uint32_t read = Read(&w, e, 64);
        for (uint32_t i = 0; i < read; ++i)
        {
            if (e[i].node == node)
            {
                *(e[i].backwards ? backwards : forwards) += e[i].count;
            }
        }
    }
    mtwnDestroyContext(w.context);
}

// A mark in a timeline eased by an easing mtwnIsEasingMonotonic calls
// monotonic is crossed once however the frames fall: CSS's ease and
// cubic-bezier(1, 0, 0, 1), solved to a tolerance as a keyframe's are,
// step down an ulp next to their end, where a frame landing on the step
// and one past it would cross a mark at the end twice; a linear() segment
// can end an ulp past its point, stepping down there.
static void TestEasedTimelineMarks(void)
{
    mtwnEasing easings[4];
    CHECK(mtwnMakeCssEasing(mtwn_cssEase, &easings[0]) == mtwn_success, "ease");
    CHECK(mtwnMakeCssEasing(mtwn_cssEaseInOut, &easings[1]) == mtwn_success, "ease-in-out");
    CHECK(mtwnMakeCubicBezierEasing(1.0, 0.0, 0.0, 1.0, &easings[2]) == mtwn_success, "a bezier");
    CHECK(mtwnMakePennerEasing(mtwn_easingCirc, mtwn_easeOut, &easings[3]) == mtwn_success, "circ");
    double below = nextafter(1.0, 0.0);
    const double marks[4] = {1.0, below, nextafter(below, 0.0), 0.5};
    int wrong = 0;
    for (int i = 0; i < 4; ++i)
    {
        for (int m = 0; m < 4; ++m)
        {
            uint64_t forwards[2] = {0, 0};
            uint64_t backwards[2] = {0, 0};
            EasedMarks(&easings[i], marks[m], s_lastFrames, &forwards[0], &backwards[0]);
            EasedMarks(&easings[i], marks[m], s_noFrames, &forwards[1], &backwards[1]);
            wrong += forwards[0] != 1 || forwards[1] != 1 || backwards[0] != 0 || backwards[1] != 0;
        }
    }
    CHECK(wrong == 0, "a mark in an eased timeline crossed once, frames dense or not");
    // linear(0.03 -100%, 0.3 1e-15%, 0.3 50%, 1): at progress 0 the share
    // of its first segment rounds to 1, where 0.03 + (0.3 - 0.03) is an ulp
    // past 0.3, and from 1e-17 it is 0.3 until 1/2: a frame at the start,
    // one on the flat and one past the end would cross a mark just above
    // 0.3 twice.
    mtwnLinearPoint points[4] = {{-1.0, 0.03}, {1e-17, 0.3}, {0.5, 0.3}, {1.0, 1.0}};
    mtwnEasing linear;
    bool monotonic = false;
    CHECK(mtwnMakeLinearPointsEasing(points, 4, &linear) == mtwn_success &&
              mtwnIsEasingMonotonic(&linear, &monotonic) == mtwn_success && monotonic,
          "a monotonic linear()");
    const double past = nextafter(0.3, 1.0);
    const double linearMarks[3] = {past, nextafter(past, 1.0), 0.75};
    wrong = 0;
    for (int m = 0; m < 3; ++m)
    {
        for (int f = s_noFrames; f <= s_firstFrames; ++f)
        {
            uint64_t forwards = 0;
            uint64_t backwards = 0;
            EasedMarks(&linear, linearMarks[m], (EasedFrames)f, &forwards, &backwards);
            wrong += forwards != 1 || backwards != 0;
        }
    }
    CHECK(wrong == 0, "a mark past a linear() point crossed once, frames dense or not");
}

// One node's records of a kind in an update's, each way.
static void CountsOf(World* w, mtwnNode node, mtwnEventKind kind, uint64_t* forwardsOut,
                     uint64_t* backwardsOut)
{
    *forwardsOut = 0;
    *backwardsOut = 0;
    mtwnEvent e[16];
    uint32_t n = Read(w, e, 16);
    for (uint32_t i = 0; i < n; ++i)
    {
        if (e[i].node == node && e[i].kind == kind)
        {
            *(e[i].backwards ? backwardsOut : forwardsOut) += e[i].count;
        }
    }
}

// The iteration mtwnComputeTiming gives an endless timing at a local time.
static double IterationAt(const mtwnTiming* timing, double local)
{
    mtwnTimingResult result;
    CHECK(mtwnComputeTiming(timing, local, false, &result) == mtwn_success, "a timing");
    return result.iteration;
}

// An endless node of 1e-308 s passes the doubles' iterations at 1.8 s:
// from there mtwnComputeTiming holds it at the end of its infinite
// iteration, and its values stand still. Between two frames before that,
// 0.5 s apart, lie 5e307 iterations, past 2^64: the most there is. From a
// frame before to one past, the same. Between two past it, none.
static void TestPastTheDoubles(void)
{
    mtwnTiming tiny = mtwnDefaultTiming();
    tiny.duration = 1e-308;
    tiny.iterations = HUGE_VAL;
    // A track, and timelines running forwards or alternating with a mark
    // at each iteration's start and marks at -1 s and 1 s, which their child
    // time never reaches.
    for (int kind = 0; kind < 3; ++kind)
    {
        World w = MakeWorld(64);
        mtwnNode node = 0;
        mtwnNode mark = 0;
        mtwnNode never[2] = {0, 0};
        if (kind == 0)
        {
            node = AddTrack(&w, 0.0, tiny.duration, tiny.iterations);
        }
        else
        {
            mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
            group.autoDuration = false;
            group.timing = tiny;
            group.timing.direction = kind == 2 ? mtwn_directionAlternate : mtwn_directionNormal;
            CHECK(mtwnClip_AddTimeline(w.context, w.clip, &group, &node) == mtwn_success &&
                      mtwnClip_AddMark(w.context, w.clip, node, At(0.0), 1, &mark) ==
                          mtwn_success &&
                      mtwnClip_AddMark(w.context, w.clip, node, At(-1.0), 2, &never[0]) ==
                          mtwn_success &&
                      mtwnClip_AddMark(w.context, w.clip, node, At(1.0), 3, &never[1]) ==
                          mtwn_success,
                  "a timeline and its marks");
            // A track for the player's binding, its records not counted.
            (void)AddTrack(&w, 0.0, 1.0, 1.0);
        }
        CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
        (void)Play(&w, true, 1.0);
        Update(&w, 0.0);
        (void)Read(&w, (mtwnEvent[16]){0}, 16);
        int wrong = 0;
        for (int k = 1; k <= 6; ++k)
        {
            Update(&w, 0.5 * k);
            mtwnEvent e[16];
            uint32_t n = Read(&w, e, 16);
            bool held =
                isinf(IterationAt(&tiny, 0.5 * (k - 1))) && isinf(IterationAt(&tiny, 0.5 * k));
            uint64_t expected = held ? 0 : UINT64_MAX;
            uint64_t counts[2][2] = {{0, 0}, {0, 0}};
            for (uint32_t i = 0; i < n; ++i)
            {
                int which = e[i].node == node && e[i].kind == mtwn_eventIteration ? 0
                            : e[i].node == mark && mark != 0                      ? 1
                                                                                  : -1;
                if (which >= 0)
                {
                    counts[which][e[i].backwards ? 1 : 0] += e[i].count;
                }
                wrong += never[0] != 0 && (e[i].node == never[0] || e[i].node == never[1]);
            }
            // Alternating, the mark is crossed both ways, and the
            // iterations made going forwards only.
            uint64_t markBack = kind == 2 ? expected : 0;
            wrong += counts[0][0] != expected || counts[0][1] != 0;
            wrong += mark != 0 && (counts[1][0] != expected || counts[1][1] != markBack);
        }
        CHECK(wrong == 0, "the most there is up to the doubles' end, none between two past it");
        mtwnDestroyContext(w.context);
    }
    // A track whose active time passes the doubles at every clip time
    // (local less a delay of -DBL_MAX): held from the start.
    World w = MakeWorld(64);
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[1].value.x = 1.0f;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.position = At(-1e300);
    track.timing.delay = -DBL_MAX;
    track.timing.iterations = HUGE_VAL;
    mtwnNode node = 0;
    CHECK(mtwnClip_AddTrack(w.context, w.clip, &track, &node) == mtwn_success, "a far track");
    CHECK(isinf(IterationAt(&track.timing, 1e300)), "past the doubles where it plays");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    (void)Play(&w, true, 1.0);
    uint64_t total = 0;
    for (int k = 0; k <= 3; ++k)
    {
        Update(&w, 0.5 * k);
        uint64_t forwards = 0;
        uint64_t backwards = 0;
        CountsOf(&w, node, mtwn_eventIteration, &forwards, &backwards);
        total += forwards + backwards;
    }
    CHECK(total == 0, "no iteration crossed where it is held");
    mtwnDestroyContext(w.context);
}

// A timeline of 1.5e308 iterations of 1e-300 s from iteration 1.7e308
// ends at 1.5e8 s, but its overall progress passes the doubles at about
// 1e7 s: from there mtwnComputeTiming holds it at the end of its infinite
// iteration. A sweep from a frame where it is held to one past its end
// crosses neither its mark, half an iteration in, nor an iteration: only
// its end.
static void TestHeldToItsEnd(void)
{
    World w = MakeWorld(64);
    mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
    group.autoDuration = false;
    group.timing.duration = 1e-300;
    group.timing.iterations = 1.5e308;
    group.timing.iterationStart = 1.7e308;
    mtwnNode node = 0;
    mtwnNode mark = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &group, &node) == mtwn_success &&
              mtwnClip_AddMark(w.context, w.clip, node, At(0.5e-300), 1, &mark) == mtwn_success,
          "a timeline held before its end, and its mark");
    // A track for the player's binding, its records not counted.
    (void)AddTrack(&w, 0.0, 1.0, 1.0);
    CHECK(isinf(IterationAt(&group.timing, 1e8)) &&
              isinf(IterationAt(&group.timing, nextafter(1.5e8, 0.0))),
          "held from 1e8 s to its end");
    CHECK(mtwnClip_Seal(w.context, w.clip) == mtwn_success, "sealed");
    (void)Play(&w, true, 1.0);
    Update(&w, 0.0);
    Update(&w, 1e8);
    (void)Read(&w, (mtwnEvent[16]){0}, 16);
    Update(&w, 2e8);
    mtwnEvent e[16];
    uint32_t n = Read(&w, e, 16);
    uint64_t crossed = 0;
    uint64_t ended = 0;
    for (uint32_t i = 0; i < n; ++i)
    {
        crossed += e[i].node == mark || (e[i].node == node && e[i].kind == mtwn_eventIteration);
        ended +=
            e[i].node == node && e[i].kind == mtwn_eventEnd && !e[i].backwards && e[i].count == 1;
    }
    CHECK(crossed == 0 && ended == 1, "from where it is held past its end: only its end");
    mtwnDestroyContext(w.context);
}

// Twin clips whose child times are the same bits: a timeline of 1000
// iterations of 1 s, swept near 500 s, and the same from iteration 500
// after a delay of 500 s, which reaches nothing before the iteration swept.
// Each holds an endless track whose iterations the first clip's 500 whole
// timeline iterations take past 2^53, the doubles' last exact integer,
// before any sweep starts. A sweep's records must not depend on that.
// Some sweeps of one double cross nothing: the clip's root runs once over
// its 1000 s, and its child time, its progress times that, takes about two
// doubles there to move.
static void TestReachedBefore(void)
{
    static const double durations[2] = {0x1p-45, 1e-18};
    static const int steps[4] = {1, 2, 7, 1000};
    int wrong = 0;
    int compared = 0;
    int recorded = 0;
    for (int d = 0; d < 2; ++d)
    {
        World w[2];
        mtwnPlayerId player[2];
        for (int t = 0; t < 2; ++t)
        {
            w[t] = MakeWorld(16);
            mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
            group.autoDuration = false;
            group.timing.duration = 1.0;
            group.timing.iterations = t == 0 ? 1000.0 : 500.0;
            group.timing.iterationStart = t == 0 ? 0.0 : 500.0;
            group.timing.delay = t == 0 ? 0.0 : 500.0;
            mtwnKeyframe keys[2];
            memset(keys, 0, sizeof keys);
            keys[1].offset = 1.0;
            keys[1].value.x = 1.0f;
            keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
            mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
            track.keyframes = keys;
            track.keyframeCount = 2;
            track.timing.duration = durations[d];
            track.timing.iterations = HUGE_VAL;
            mtwnNode node = 0;
            CHECK(mtwnClip_AddTimeline(w[t].context, w[t].clip, &group, &track.parent) ==
                          mtwn_success &&
                      mtwnClip_AddTrack(w[t].context, w[t].clip, &track, &node) == mtwn_success &&
                      mtwnClip_Seal(w[t].context, w[t].clip) == mtwn_success,
                  "twin clips");
            player[t] = Play(&w[t], true, 1.0);
            Update(&w[t], 0.0);
            CHECK(mtwnClipPlayer_Pause(w[t].context, player[t]) == mtwn_success, "paused");
        }
        for (int s = 0; s < 16; ++s)
        {
            double t1 = 500.0 + (s + 1) / 17.0;
            for (int k = 0; k < 4; ++k)
            {
                double t2 = t1;
                for (int i = 0; i < steps[k]; ++i)
                {
                    t2 = nextafter(t2, HUGE_VAL);
                }
                for (int back = 0; back < 2; ++back)
                {
                    mtwnEvent e[2][16];
                    uint32_t n[2] = {0, 0};
                    for (int t = 0; t < 2; ++t)
                    {
                        CHECK(mtwnClipPlayer_Seek(w[t].context, player[t], back ? t2 : t1) ==
                                  mtwn_success,
                              "sought");
                        (void)Read(&w[t], e[t], 16);
                        CHECK(mtwnClipPlayer_Sweep(w[t].context, player[t], back ? t1 : t2) ==
                                  mtwn_success,
                              "swept");
                        n[t] = Read(&w[t], e[t], 16);
                    }
                    bool same = n[0] == n[1];
                    recorded += n[0] > 0 ? 1 : 0;
                    for (uint32_t i = 0; same && i < n[0]; ++i)
                    {
                        const mtwnEvent* a = &e[0][i];
                        const mtwnEvent* b = &e[1][i];
                        same = a->kind == b->kind && a->node == b->node && a->count == b->count &&
                               a->backwards == b->backwards && a->clipTime == b->clipTime &&
                               a->firstIteration == b->firstIteration &&
                               a->lastIteration == b->lastIteration;
                    }
                    wrong += same ? 0 : 1;
                    ++compared;
                }
            }
        }
        mtwnDestroyContext(w[0].context);
        mtwnDestroyContext(w[1].context);
    }
    CHECK(wrong == 0 && compared == 256 && recorded > 200,
          "a sweep's records the same whatever came before it");
}

// A track's iteration in a timeline at a clip time, as mtwnComputeTiming
// gives it through the timeline.
static double TrackIn(const mtwnTiming* timeline, const mtwnTiming* track, double t)
{
    mtwnTiming group = *timeline;
    group.fill = mtwn_fillBoth;
    mtwnTimingResult result;
    CHECK(mtwnComputeTiming(&group, t, false, &result) == mtwn_success, "the timeline's timing");
    mtwnTiming own = *track;
    own.fill = mtwn_fillBoth;
    return IterationAt(&own, result.transformedProgress * group.duration);
}

// The track's iteration in a timeline of 1000 iterations of 1 s.
static double TrackIterationAt(const mtwnTiming* track, double t)
{
    mtwnTiming group = mtwnDefaultTiming();
    group.duration = 1.0;
    group.iterations = 1000.0;
    return TrackIn(&group, track, t);
}

// An endless track of 1e-18 s in a timeline of 1000 iterations of 1 s,
// swept from inside one timeline iteration into the next and past the
// timeline's end. Each record's first and last iteration and its count lie
// within 10^7 of the track's iterations at the sweep's ends, as the timing
// model gives them: a double there is about 5.7e4 of them, and the
// crossings' times fall within a few doubles of the ends. Taken as what
// each end reaches from the clip's start, they would be about 10^17 off.
static void TestIterationEnds(void)
{
    World w = MakeWorld(16);
    mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
    group.autoDuration = false;
    group.timing.duration = 1.0;
    group.timing.iterations = 1000.0;
    mtwnKeyframe keys[2];
    memset(keys, 0, sizeof keys);
    keys[1].offset = 1.0;
    keys[1].value.x = 1.0f;
    keys[0].easing = keys[1].easing = mtwnMakeLinearEasing();
    mtwnClipTrackDef track = mtwnDefaultClipTrackDef();
    track.keyframes = keys;
    track.keyframeCount = 2;
    track.timing.duration = 1e-18;
    track.timing.iterations = HUGE_VAL;
    mtwnNode node = 0;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &group, &track.parent) == mtwn_success &&
              mtwnClip_AddTrack(w.context, w.clip, &track, &node) == mtwn_success &&
              mtwnClip_Seal(w.context, w.clip) == mtwn_success,
          "a timeline of a tiny track");
    mtwnPlayerId player = Play(&w, true, 1.0);
    Update(&w, 0.0);
    CHECK(mtwnClipPlayer_Pause(w.context, player) == mtwn_success, "paused");
    int wrong = 0;
    for (int s = 0; s < 8; ++s)
    {
        for (int past = 0; past < 2; ++past)
        {
            double t1 = 998.0 + past + (s + 1) / 17.0;
            double t2 = 999.5 + past;
            CHECK(mtwnClipPlayer_Seek(w.context, player, t1) == mtwn_success, "sought");
            mtwnEvent e[16];
            (void)Read(&w, e, 16);
            CHECK(mtwnClipPlayer_Sweep(w.context, player, t2) == mtwn_success, "swept");
            uint32_t n = Read(&w, e, 16);
            double from = TrackIterationAt(&track.timing, t1);
            double to = TrackIterationAt(&track.timing, t2 < 1000.0 ? t2 : 1000.0);
            int found = 0;
            for (uint32_t i = 0; i < n; ++i)
            {
                if (e[i].node != node || e[i].kind != mtwn_eventIteration || e[i].backwards)
                {
                    continue;
                }
                ++found;
                // Into the next timeline iteration the track starts again:
                // its crossings run from t1's iteration to the timeline
                // iteration's end, then from 1 to t2's.
                double end = past ? to : TrackIterationAt(&track.timing, 999.0 - 0x1p-40);
                double count = past ? to - from : (end - from) + to;
                wrong += fabs(e[i].firstIteration - from) > 1e7;
                wrong += fabs(e[i].lastIteration - to) > 1e7;
                wrong += fabs((double)e[i].count - count) > 1e7;
            }
            wrong += found != 1;
        }
    }
    CHECK(wrong == 0, "a sweep's first and last iteration and count where the timing puts them");
    mtwnDestroyContext(w.context);
    // Four alternating iterations of 1 s around a track of 1e-308 s, played
    // in frames of 0.25 s: each timeline iteration covers about 1e308 of
    // the track's, a double of time near 4 s about 9e292. The frames to 3 s
    // and to the timeline's end, 4 s, end where the timing puts the track.
    w = MakeWorld(16);
    group.timing.iterations = 4.0;
    group.timing.direction = mtwn_directionAlternate;
    track.timing.duration = 1e-308;
    CHECK(mtwnClip_AddTimeline(w.context, w.clip, &group, &track.parent) == mtwn_success &&
              mtwnClip_AddTrack(w.context, w.clip, &track, &node) == mtwn_success &&
              mtwnClip_Seal(w.context, w.clip) == mtwn_success,
          "alternating iterations of a tinier track");
    (void)Play(&w, true, 1.0);
    wrong = 0;
    for (int k = 0; k <= 16; ++k)
    {
        Update(&w, 0.25 * k);
        mtwnEvent e[16];
        uint32_t n = Read(&w, e, 16);
        double end = TrackIn(&group.timing, &track.timing, 0.25 * k);
        for (uint32_t i = 0; i < n; ++i)
        {
            if ((k == 12 || k == 16) && e[i].node == node && e[i].kind == mtwn_eventIteration)
            {
                wrong += fabs(e[i].lastIteration - end) > 1e296;
            }
        }
    }
    CHECK(wrong == 0,
          "a frame's last iteration where the timing puts it, at the timeline's end too");
    mtwnDestroyContext(w.context);
}

// MTWN_MAX_CLIP_DEPTH nested timelines, each endless, a third of its
// parent's duration and starting a seventh of it before its parent's
// iteration, so at every level a child runs from before its parent's
// iteration to past its end, with a mark at the bottom. A sweep across the
// top timeline's iteration end parts the two ends' iterations at every
// level: a count that walked both parts on at each would take 2^32 walks.
// The sweep's crossings are its two halves'.
static void TestDeepNesting(void)
{
    World w = MakeWorld(64);
    mtwnClipDef clipDef = mtwnDefaultClipDef();
    clipDef.nodeCapacity = MTWN_MAX_CLIP_DEPTH + 8;
    mtwnClipId clip = {0, 0};
    CHECK(mtwnCreateClip(w.context, &clipDef, &clip) == mtwn_success, "a deep clip");
    mtwnNode parent = MTWN_ROOT_NODE;
    double duration = 1.0;
    bool made = true;
    for (uint32_t j = 0; j < MTWN_MAX_CLIP_DEPTH; ++j)
    {
        mtwnClipTimelineDef group = mtwnDefaultClipTimelineDef();
        group.parent = parent;
        group.autoDuration = false;
        group.timing.duration = j == 0 ? 1.0 : duration / 3.0;
        group.timing.iterations = j == 0 ? 4.0 : HUGE_VAL;
        group.position = At(j == 0 ? 0.0 : -duration / 7.0);
        made = made && mtwnClip_AddTimeline(w.context, clip, &group, &parent) == mtwn_success;
        duration = group.timing.duration;
    }
    mtwnNode mark = 0;
    CHECK(made &&
              mtwnClip_AddMark(w.context, clip, parent, At(duration * 0.25), 1, &mark) ==
                  mtwn_success &&
              mtwnClip_Seal(w.context, clip) == mtwn_success,
          "timelines nested to the limit");
    mtwnClipPlayerDef def = mtwnDefaultClipPlayerDef();
    def.clip = clip;
    def.keep = true;
    mtwnPlayerId player = {0, 0};
    CHECK(mtwnCreateClipPlayer(w.context, &def, &player) == mtwn_success, "its player");
    Update(&w, 0.0);
    CHECK(mtwnClipPlayer_Pause(w.context, player) == mtwn_success, "paused");
    static const double ends[3][2] = {{0.9, 1.1}, {0.9, 1.0}, {1.0, 1.1}};
    uint64_t crossed[3] = {0, 0, 0};
    for (int k = 0; k < 3; ++k)
    {
        mtwnEvent e[64];
        CHECK(mtwnClipPlayer_Seek(w.context, player, ends[k][0]) == mtwn_success, "sought");
        (void)Read(&w, e, 64);
        CHECK(mtwnClipPlayer_Sweep(w.context, player, ends[k][1]) == mtwn_success, "swept");
        uint32_t n = Read(&w, e, 64);
        for (uint32_t i = 0; i < n; ++i)
        {
            crossed[k] += e[i].node == mark ? e[i].count : 0;
        }
    }
    CHECK(crossed[0] > 1000000 && crossed[0] == crossed[1] + crossed[2],
          "a sweep through timelines nested to the limit is counted, as its halves are");
    mtwnDestroyContext(w.context);
}

int main(void)
{
    TestDeepNesting();
    TestIterationEnds();
    TestReachedBefore();
    TestPastTheDoubles();
    TestHeldToItsEnd();
    TestEasedTimelineMarks();
    TestJumpStartMarks();
    TestReverseAfterReducedFinish();
    TestUnderAZeroTimeline();
    TestEndlessTimelineStart();
    TestUnderZeroTimelines();
    TestZeroTimelineIteration();
    TestHeldReversedTimeline();
    TestReflectedJumpStart();
    TestHoldEdges();
    TestOneCrossingIterations();
    TestEdgeIterations();
    TestPlayed();
    TestNoQueue();
    TestStall();
    TestBackwards();
    TestIterationLeftBackwards();
    TestIterationNamedBetweenDoubles();
    TestIterationLeftAtTheExactCrossing();
    TestSeeks();
    TestSpans();
    TestLeftBeforeEntered();
    TestPassedOverAtOnce();
    TestIdleSweep();
    TestRewindAndRates();
    TestRateZeroFirst();
    TestCountAtTheTop();
    TestSameTime();
    TestTransitions();
    TestQueue();
    TestOverflow();
    TestIterationStart();
    TestBoundaryPlay();
    TestSettledBoundary();
    TestSettledReversedParent();
    TestSharedRecords();
    TestOrder();
    TestPaths();
    TestEndlessNoIterations();
    TestUnderReversedEndless();
    TestPointPassedBack();
    TestHeldAfterSeek();
    TestPlayAtStart();
    return s_failures == 0 ? 0 : 1;
}
