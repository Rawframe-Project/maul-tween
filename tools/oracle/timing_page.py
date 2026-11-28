#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sirac Ozmen
#
# Web Animations timing in a real browser: the cases of timing_oracle.py
# that Web Animations Level 1 itself can express, run through Chromium's
# KeyframeEffect.getComputedTiming() and compared with what the oracle,
# and so Maul Tween (test/test_timing.c), computes. The oracle is the
# specification's text written again, so a misreading it shares with the
# library only a browser can show.
#
# A case Level 1 can express has no repeat delay (Maul Tween's own), an
# effect rate of 1 (Level 2's effect playback rate is not in browsers),
# and where an iteration runs backwards, the easing run back (Maul
# Tween's other alternate easing is its own). A sweep backwards is an
# animation at playback rate -1. Every time the oracle draws is on
# 1/64 s, so in milliseconds and in Chromium's microseconds it is exact,
# and every result must agree to the bit.
#
#   tools/oracle/timing_page.py write DIR      writes DIR/timing.html
#   tools/oracle/run-in-container.sh chromium DIR/timing.html
#   tools/oracle/timing_page.py compare TEXT   compares the page's text
#
# compare exits 1 on any difference and prints each, at most 20.

import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import timing_oracle as oracle  # noqa: E402

FILLS = ["none", "forwards", "backwards", "both"]
DIRECTIONS = ["normal", "reverse", "alternate", "alternate-reverse"]
EASINGS = ["linear", "steps(4, start)", "steps(3, end)"]


def expressible(t):
    runs_back = t["alternate"] == oracle.RUNS_BACK or t["easing"] == oracle.LINEAR
    return t["repeatDelay"] == 0.0 and t["rate"] == 1.0 and runs_back


def drawn():
    """Cases of Level 1's fields alone, drawn as timing_oracle.py draws
    its own, at the boundaries that matter and on 1/64 s between them."""
    random = oracle.SplitMix64(1243)
    out = []
    for _ in range(3000):
        t = {
            "delay": random.pick([-2.0, -1.0, -0.5, 0.0, 0.25, 0.5, 1.0, 2.0]),
            "endDelay": random.pick([-2.0, -0.5, 0.0, 0.0, 0.5, 1.5]),
            "iterationStart": random.pick([0.0, 0.0, 0.25, 0.5, 1.75, 2.0, 3.0]),
            "iterations": random.pick([0.0, 0.5, 1.0, 1.0, 2.0, 2.5, 3.0, oracle.INF]),
            "duration": random.pick([0.0, 0.5, 1.0, 1.0, 2.0, oracle.INF]),
            "repeatDelay": 0.0,
            "rate": 1.0,
            "fill": random.pick([oracle.FILL_NONE, oracle.FILL_FORWARDS, oracle.FILL_BACKWARDS,
                                 oracle.FILL_BOTH]),
            "direction": random.pick([oracle.NORMAL, oracle.REVERSE, oracle.ALTERNATE,
                                      oracle.ALTERNATE_REVERSE]),
            "alternate": oracle.RUNS_BACK,
            "easing": random.pick([oracle.LINEAR, oracle.STEPS_4_START, oracle.STEPS_3_END]),
        }
        probe = oracle.compute(t, 0.0, False)
        marks = [t["delay"], t["delay"] + probe["activeDuration"], probe["endTime"], 0.0]
        local = random.pick(marks) if random.next() % 2 == 0 else (
            (random.next() % 1025) / 64.0 - 4.0)
        if math.isinf(local) or math.isnan(local):
            local = 1.0
        backwards = random.next() % 3 == 0
        out.append((t, local, backwards, oracle.compute(t, local, backwards)))
    return out


def chosen():
    """timing_oracle.py's cases Level 1 can express, then the drawn ones."""
    kept = [(t, local, backwards, result) for t, local, backwards, result in oracle.cases()
            if expressible(t)]
    return kept + drawn()


def number(value):
    """A double as JSON can carry it: infinities as strings."""
    if math.isinf(value):
        return "Infinity" if value > 0 else "-Infinity"
    return value


PAGE = """<!doctype html>
<meta charset="utf-8">
<title>Web Animations timing</title>
<pre id="out"></pre>
<script>
const cases = %s;
const big = (v) => (typeof v === "string" ? Number(v) : v);
const ms = (s) => big(s) * 1000;
const lines = [];
for (const c of cases) {
  const effect = new KeyframeEffect(null, null, {
    delay: ms(c.delay),
    endDelay: ms(c.endDelay),
    iterationStart: big(c.iterationStart),
    iterations: big(c.iterations),
    duration: ms(c.duration),
    direction: c.direction,
    fill: c.fill,
    easing: c.easing,
  });
  const animation = new Animation(effect, document.timeline);
  animation.playbackRate = c.backwards ? -1 : 1;
  animation.currentTime = ms(c.local);
  const timing = effect.getComputedTiming();
  const seconds = (v) => (v === null ? null : String(v / 1000));
  lines.push(JSON.stringify({
    activeDuration: seconds(timing.activeDuration),
    endTime: seconds(timing.endTime),
    progress: timing.progress === null ? null : String(timing.progress),
    currentIteration: timing.currentIteration === null ? null : String(timing.currentIteration),
  }));
}
document.getElementById("out").textContent = "DONE " + cases.length + "\\n" + lines.join("\\n");
</script>
"""


def write(folder):
    cases = []
    for t, local, backwards, _ in chosen():
        cases.append({
            "delay": number(t["delay"]),
            "endDelay": number(t["endDelay"]),
            "iterationStart": number(t["iterationStart"]),
            "iterations": number(t["iterations"]),
            "duration": number(t["duration"]),
            "direction": DIRECTIONS[t["direction"]],
            "fill": FILLS[t["fill"]],
            "easing": EASINGS[t["easing"]],
            "local": number(local),
            "backwards": backwards,
        })
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, "timing.html")
    with open(path, "w", encoding="utf-8", newline="\n") as out:
        out.write(PAGE % json.dumps(cases))
    print("timing_page: %d cases in %s" % (len(cases), path))


def chromium_departs(t, want):
    """Where Chromium departs from Level 1, which the oracle follows: an
    infinite current iteration under alternate-reverse. Level 1 increments
    the iteration for alternate-reverse and then says that if it is
    infinity the direction is forwards; Chromium runs it backwards, so its
    progress is the directed one's complement."""
    return math.isinf(want["iteration"]) and t["direction"] == oracle.ALTERNATE_REVERSE


def same(want, got):
    """The oracle's double against the browser's text: NaN as null."""
    if math.isnan(want):
        return got is None
    return got is not None and float(got) == want


def compare(text_path):
    lines = open(text_path, encoding="utf-8").read().splitlines()
    rows = [json.loads(line) for line in lines[1:] if line.strip()]
    cases = chosen()
    if len(rows) != len(cases):
        sys.exit("timing_page: %d results for %d cases" % (len(rows), len(cases)))
    differences = 0
    departures = 0
    for (t, local, backwards, want), got in zip(cases, rows):
        # The browser's endTime and activeDuration are the effect's; its
        # progress is the transformed progress and its currentIteration
        # the current iteration, both null where the active time is.
        checks = [("activeDuration", want["activeDuration"]), ("endTime", want["endTime"]),
                  ("progress", want["transformed"]), ("currentIteration", want["iteration"])]
        wrong = [(name, value, got[name]) for name, value in checks if not same(value, got[name])]
        if wrong and chromium_departs(t, want) and [w[0] for w in wrong] == ["progress"]:
            departures += 1
            continue
        if wrong:
            differences += 1
            if differences <= 20:
                print("case %s at %s%s:" % (json.dumps(t), local, " backwards" if backwards else ""))
                for name, value, seen in wrong:
                    print("  %s: oracle %r, Chromium %r" % (name, value, seen))
    print("timing_page: %d cases, %d differ, %d where Chromium departs from Level 1" %
          (len(cases), differences, departures))
    sys.exit(1 if differences else 0)


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "write":
        write(sys.argv[2])
    elif len(sys.argv) == 3 and sys.argv[1] == "compare":
        compare(sys.argv[2])
    else:
        sys.exit("usage: timing_page.py write DIR | compare TEXT")


if __name__ == "__main__":
    main()
