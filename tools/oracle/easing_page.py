#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sirac Ozmen
#
# CSS Easing in a real browser: the easings of easing_oracle.py run
# through Chromium's KeyframeEffect.getComputedTiming() and compared with
# what the oracle, and so Maul Tween (test/test_easing.c), computes. The
# oracle is the specification's text written again, so a misreading it
# shares with the library only a browser can show.
#
# Each case is an effect of 1 s in the normal direction, its easing's
# input read from a twin effect with the linear easing: in the active
# phase on the oracle's progress, in the before phase (filled backwards,
# and at the start going backwards, where the before flag is set) from
# each iteration start, and after a fractional end. A reversed direction
# runs the easing back (Web Animations), which tools/oracle/timing_page.py
# checks with the timing model. Against the oracle at the browser's own
# input:
#
# - steps() to the bit, the before flag included;
# - linear() within the bound of a plain evaluation in doubles,
#   6 u |product| + u |result| (the library rounds once, within an ulp);
# - cubic-bezier() within 1e-7 |dy/dx| + 2^-52 |dy/dt| plus the oracle's
#   allowance for evaluating y: Chromium solves to 1e-7 in x
#   (gfx::CubicBezier's epsilon), the library to 1e-14; at 0 and 1, where
#   the library is exact, Chromium within that allowance alone.
#
#   tools/oracle/easing_page.py write DIR      writes DIR/easing.html
#   tools/oracle/run-in-container.sh chromium DIR/easing.html
#   tools/oracle/easing_page.py compare TEXT   compares the page's text
#
# It knows one place where Chromium departs from the specification's
# text: for jump-start and jump-both it adds the jump to the input times
# the steps before the floor, where CSS Easing Level 1's algorithm
# (§2.3.1, https://www.w3.org/TR/css-easing-1/#step-easing-algo, steps 1
# and 2) floors first and then increments, so a double just below a step,
# whose product falls an ulp below an integer, rounds onto it in the sum
# and jumps a step early. Floored first, the step is the same whether the
# product is taken in doubles or exactly, so Chromium is wrong there.
# Those cases are counted apart and do not fail.
#
# compare exits 1 on any difference and prints each, at most 20.

import json
import math
import os
import sys
from decimal import Decimal
from fractions import Fraction

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import easing_oracle as oracle  # noqa: E402

# Chromium's bezier solve stops within this of x.
CHROMIUM_EPSILON = Decimal("1e-7")


def chosen():
    """(easing, timing, local time, backwards, before flag) for each case."""
    cases = []
    starts = oracle.inputs(True) + [1.5, 2.2]
    for i, (_, curve) in enumerate(oracle.EASINGS):
        for x in oracle.inputs(curve[0] == oracle.STEPS):
            cases.append((i, (0.0, 0.0, 1.0), x, False, False))
        for s in starts if curve[0] == oracle.STEPS else oracle.inputs(False):
            cases.append((i, (1.0, s, 1.0), 0.5, False, True))
            cases.append((i, (1.0, s, 1.0), 1.0, True, True))
            cases.append((i, (0.0, s, 0.75), 2.0, False, False))
    return cases


PAGE = """<!doctype html>
<meta charset="utf-8">
<title>CSS Easing</title>
<pre id="out"></pre>
<script>
const easings = %s;
const cases = %s;
const lines = [];
const twin = new KeyframeEffect(null, null, {duration: 1000});
const eased = new KeyframeEffect(null, null, {duration: 1000});
const twinAnimation = new Animation(twin, document.timeline);
const easedAnimation = new Animation(eased, document.timeline);
function run(effect, animation, c, easing) {
  effect.updateTiming({delay: c[1] * 1000, iterationStart: c[2], iterations: c[3],
                       duration: 1000, fill: "both", easing});
  animation.playbackRate = c[5] ? -1 : 1;
  animation.currentTime = c[4] * 1000;
  const progress = effect.getComputedTiming().progress;
  return progress === null ? "null" : String(progress);
}
for (const c of cases) {
  lines.push(run(twin, twinAnimation, c, "linear") + " " +
             run(eased, easedAnimation, c, easings[c[0]]));
}
document.getElementById("out").textContent = "DONE " + cases.length + "\\n" + lines.join("\\n");
</script>
"""


def write(folder):
    cases = [[i, t[0], t[1], t[2], local, backwards]
             for i, t, local, backwards, _ in chosen()]
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, "easing.html")
    with open(path, "w", encoding="utf-8", newline="\n") as out:
        out.write(PAGE % (json.dumps([text for text, _ in oracle.EASINGS]), json.dumps(cases)))
    print("easing_page: %d cases in %s" % (len(cases), path))


def window(curve, x, before):
    """The doubles Chromium's result may lie between."""
    kind, data = curve
    if kind == oracle.LINEAR:
        value, bound = oracle.linear(data, x)
        return oracle.down(value - bound), oracle.up(value + bound)
    if kind != oracle.BEZIER:
        return oracle.expected(curve, x, before)
    value, bound = oracle.bezier(data, x, CHROMIUM_EPSILON)
    if x <= 0.0 or x >= 1.0:
        # The library keeps the ends exact; Chromium evaluates y there too.
        bound = 8 * Decimal(2) ** -53 * (1 + 3 * (abs(Decimal(data[1])) + abs(Decimal(data[3]))))
    if bound.is_infinite():
        return -math.inf, math.inf
    b = Fraction(bound)
    return oracle.down(value - b), oracle.up(value + b)


def chromium_departs(curve, x, before, y):
    """Where Chromium's steps(), adding the jump before the floor, gives y
    and the specification's text does not."""
    kind, data = curve
    if kind != oracle.STEPS or data[1] not in (oracle.JUMP_START, oracle.JUMP_BOTH):
        return False
    n, position = data
    jumps = n if position == oracle.JUMP_START else n + 1
    scaled = x * n
    current = math.floor(scaled + 1.0)
    if before and scaled == math.floor(scaled):
        current -= 1
    current = min(max(current, 0), jumps)
    return current / jumps == y


def compare(text_path):
    lines = open(text_path, encoding="utf-8").read().splitlines()
    rows = [line.split() for line in lines[1:] if line.strip()]
    cases = chosen()
    if len(rows) != len(cases):
        sys.exit("easing_page: %d results for %d cases" % (len(rows), len(cases)))
    differences = 0
    departures = 0
    for (i, t, local, backwards, before), (x_text, y_text) in zip(cases, rows):
        text, curve = oracle.EASINGS[i]
        if x_text == "null" or y_text == "null":
            differences += 1
            if differences <= 20:
                print("%s at %s: no progress (%s %s)" % (text, local, x_text, y_text))
            continue
        x, y = float(x_text), float(y_text)
        low, high = window(curve, x, before)
        if not low <= y <= high and chromium_departs(curve, x, before, y):
            departures += 1
        elif not low <= y <= high:
            differences += 1
            if differences <= 20:
                print("%s at %r%s (delay %r, iteration start %r, iterations %r, local %r%s): "
                      "Chromium %r, oracle [%r, %r]" %
                      (text, x, " before" if before else "", t[0], t[1], t[2], local,
                       " backwards" if backwards else "", y, low, high))
    print("easing_page: %d cases, %d differ, %d where Chromium departs from the text" %
          (len(cases), differences, departures))
    sys.exit(1 if differences else 0)


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "write":
        write(sys.argv[2])
    elif len(sys.argv) == 3 and sys.argv[1] == "compare":
        compare(sys.argv[2])
    else:
        sys.exit("usage: easing_page.py write DIR | compare TEXT")


if __name__ == "__main__":
    main()
