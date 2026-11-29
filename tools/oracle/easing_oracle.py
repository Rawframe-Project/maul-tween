#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sirac Ozmen
#
# A reference for CSS Easing Level 2's steps(), linear() and
# cubic-bezier(), on inputs from 0 to 1, each input double taken exactly:
#
# - steps() is the specification's algorithm with its before flag, run in
#   doubles as the specification's text reads, the input times the steps
#   rounded once (where that product rounds onto an integer the floor is
#   that integer, as in browsers); its result is the one double the
#   library must give;
# - linear() canonicalizes its points as the caller's array holds them,
#   in doubles, which the library must write to the bit, and interpolates
#   between them in exact rationals; the library carries each step's
#   error and rounds once, within half an ulp plus a few u^2 of the
#   product. On these inputs it must give one of the two doubles around
#   the result, which it does even for the two lines crossing 0, whose
#   products are some 2^54 and 2^55 times their results; a line that
#   cancels further can leave it more than an ulp off;
# - cubic-bezier() is solved for x(t) = x by bisection in 60-digit
#   decimals. The library solves to 1e-14 in x or a bracket under 2^-52
#   in t (docs/internals/easing.md), so it must give a double within
#   1e-14 |dy/dx| + 2^-52 |dy/dt| of the result, plus eight half ulps of
#   the curve's largest term for evaluating y.
#
# It writes test/generated/easing_cases.h; tools/oracle/easing_page.py
# runs the same easings in Chromium and compares them with this.
#
# usage: easing_oracle.py [--check]

import math
import os
import sys
from decimal import Decimal, getcontext
from fractions import Fraction

getcontext().prec = 60
PATH = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "test", "generated",
                    "easing_cases.h")

STEPS, BEZIER, LINEAR = 0, 1, 2
JUMP_START, JUMP_END, JUMP_NONE, JUMP_BOTH = 0, 1, 2, 3
POSITIONS = {JUMP_START: "jump-start", JUMP_END: "jump-end", JUMP_NONE: "jump-none",
             JUMP_BOTH: "jump-both"}

# Each easing: its CSS text and (kind, data). A keyword is the curve it
# names; the C side makes it with mtwnMakeCssEasing where that is its
# maker (KEYWORDS).
EASINGS = []
for n in [1, 2, 3, 4, 5, 10]:
    for p in [JUMP_START, JUMP_END, JUMP_NONE, JUMP_BOTH]:
        if p == JUMP_NONE and n < 2:
            continue
        EASINGS.append(("steps(%d, %s)" % (n, POSITIONS[p]), (STEPS, (n, p))))
KEYWORDS = {
    "ease": ("mtwn_cssEase", (BEZIER, (0.25, 0.1, 0.25, 1.0))),
    "ease-in": ("mtwn_cssEaseIn", (BEZIER, (0.42, 0.0, 1.0, 1.0))),
    "ease-out": ("mtwn_cssEaseOut", (BEZIER, (0.0, 0.0, 0.58, 1.0))),
    "ease-in-out": ("mtwn_cssEaseInOut", (BEZIER, (0.42, 0.0, 0.58, 1.0))),
    "step-start": ("mtwn_cssStepStart", (STEPS, (1, JUMP_START))),
    "step-end": ("mtwn_cssStepEnd", (STEPS, (1, JUMP_END))),
}
for name, (_, curve) in KEYWORDS.items():
    EASINGS.append((name, curve))
for b in [(0.1, 0.7, 1.0, 0.1), (0.68, -0.55, 0.27, 1.55), (0.0, 0.0, 1.0, 1.0),
          (0.5, 1.5, 0.5, -0.5), (1.0, 0.0, 0.0, 1.0), (0.0, 1.0, 0.0, 1.0), (1.0, 0.0, 1.0, 0.0),
          (0.3, 2.0, 0.7, -1.0), (0.01, 0.0, 0.99, 1.0), (0.25, 0.25, 0.75, 0.75)]:
    EASINGS.append(("cubic-bezier(%s)" % ", ".join(repr(v) for v in b), (BEZIER, b)))
N = None
for text, points in [
    ("linear(0, 0.25, 1)", [(N, 0.0), (N, 0.25), (N, 1.0)]),
    ("linear(0, 0.25 75%, 1)", [(N, 0.0), (0.75, 0.25), (N, 1.0)]),
    ("linear(0, 0.5 25% 75%, 1)", [(N, 0.0), (0.25, 0.5), (0.75, 0.5), (N, 1.0)]),
    ("linear(0, 1 50%, 0 50%, 1)", [(N, 0.0), (0.5, 1.0), (0.5, 0.0), (N, 1.0)]),
    ("linear(0, 1 60%, 0.5 40%, 1)", [(N, 0.0), (0.6, 1.0), (0.4, 0.5), (N, 1.0)]),
    ("linear(-0.5, 1.5)", [(N, -0.5), (N, 1.5)]),
    ("linear(0, 0.1, 0.3, 0.7, 0.9, 1)",
     [(N, 0.0), (N, 0.1), (N, 0.3), (N, 0.7), (N, 0.9), (N, 1.0)]),
    ("linear(0 10%, 1 90%)", [(0.1, 0.0), (0.9, 1.0)]),
    ("linear(0, 0.3 20%, 0.6, 0.7, 1 90%, 1)",
     [(N, 0.0), (0.2, 0.3), (N, 0.6), (N, 0.7), (0.9, 1.0), (N, 1.0)]),
    ("linear(1, 0)", [(N, 1.0), (N, 0.0)]),
    ("linear(0, 0.5 33.3333%, 1)", [(N, 0.0), (0.333333, 0.5), (N, 1.0)]),
    # Crossing 0, where a sample rounded step by step cancels.
    ("linear(-0.3, 0.7)", [(N, -0.3), (N, 0.7)]),
    ("linear(-0.3, 0.5)", [(N, -0.3), (N, 0.5)]),
]:
    EASINGS.append((text, (LINEAR, points)))


def inputs(sides):
    """Progress from 0 to 1: on 1/32, and k/n for n of 3, 5, 7 and 10, with
    the doubles either side for steps, where a step's product rounds or
    not."""
    out = set(k / 32 for k in range(33))
    for n in (3, 5, 7, 10):
        for k in range(1, n):
            x = k / n
            out |= {x, math.nextafter(x, 0.0), math.nextafter(x, 1.0)} if sides else {x}
    return sorted(out)


def steps(n, position, x, before):
    jumps = {JUMP_START: n, JUMP_END: n, JUMP_NONE: n - 1, JUMP_BOTH: n + 1}[position]
    scaled = x * n
    current = math.floor(scaled)
    if position in (JUMP_START, JUMP_BOTH):
        current += 1
    if before and scaled == math.floor(scaled):
        current -= 1
    if x >= 0 and current < 0:
        current = 0
    if x <= 1 and current > jumps:
        current = jumps
    return current / jumps


def canonical(points):
    """CSS's canonical points, in doubles as the caller's array holds them:
    a missing first input 0, a missing last one 1 or the largest before
    it, an input below an earlier one raised to it, and each run still
    missing spread evenly, previous + (next - previous) * (j / gaps), as
    the specification's text reads in doubles."""
    pts = [[a, b] for a, b in points]
    if pts[0][0] is None:
        pts[0][0] = 0.0
    if pts[-1][0] is None:
        pts[-1][0] = max([1.0] + [q[0] for q in pts if q[0] is not None])
    largest = pts[0][0]
    for q in pts:
        if q[0] is not None:
            q[0] = max(q[0], largest)
            largest = q[0]
    i = 1
    while i < len(pts):
        if pts[i][0] is None:
            j = i
            while pts[j][0] is None:
                j += 1
            a, b, gaps = pts[i - 1][0], pts[j][0], float(j - i + 1)
            for k in range(i, j):
                pts[k][0] = a + (b - a) * (float(k - i + 1) / gaps)
            i = j
        i += 1
    return pts


def linear(points, x):
    """The exact output from the canonical points: the segment of the last
    point at or before x (the first or last segment outside the points), a
    point's own output where its segment has no width; and the bound on a
    plain evaluation's error. Evaluated as a + ((x - a_in) / (b_in - a_in))
    (b - a), the sample rounds five times inside the product and once
    adding it, so it lies within 6 u |product| + u |result| of the exact
    one, u = 2^-53, the second-order terms included."""
    pts = [[Fraction(a), Fraction(b)] for a, b in canonical(points)]
    x = Fraction(x)
    if x < pts[0][0]:
        a, b = pts[0], pts[1]
    elif x >= pts[-1][0]:
        a, b = pts[-2], pts[-1]
    else:
        k = max(i for i in range(len(pts)) if pts[i][0] <= x)
        a, b = pts[k], pts[k + 1]
    if b[0] == a[0]:
        return b[1], Fraction(0)
    product = (x - a[0]) / (b[0] - a[0]) * (b[1] - a[1])
    value = a[1] + product
    u = Fraction(1, 2 ** 53)
    return value, 6 * u * abs(product) + u * abs(value)


def bezier(p, x, epsilon=Decimal("1e-14")):
    """The exact output and the bound on the error of a solve that stops
    within epsilon of x: the library's by default."""
    if x <= 0.0 or x >= 1.0:
        return Fraction(x), Decimal(0)
    x1, y1, x2, y2 = (Decimal(v) for v in p)
    target = Decimal(x)

    def at(t, a, b):
        return 3 * (1 - t) ** 2 * t * a + 3 * (1 - t) * t * t * b + t ** 3

    def slope(t, a, b):
        return 3 * (1 - t) ** 2 * a + 6 * (1 - t) * t * (b - a) + 3 * t * t * (1 - b)

    lo, hi = Decimal(0), Decimal(1)
    for _ in range(200):
        mid = (lo + hi) / 2
        if at(mid, x1, x2) < target:
            lo = mid
        else:
            hi = mid
    t = (lo + hi) / 2
    y = at(t, y1, y2)
    dxdt = slope(t, x1, x2)
    dydt = slope(t, y1, y2)
    if dxdt == 0:
        return Fraction(y), Decimal("Infinity")
    terms = 1 + 3 * (abs(y1) + abs(y2))
    bound = (abs(dydt / dxdt) * epsilon + abs(dydt) * Decimal(2) ** -52 +
             8 * Decimal(2) ** -53 * terms)
    return Fraction(y), bound


def down(v):
    d = float(v)
    return d if Fraction(d) <= v else math.nextafter(d, -math.inf)


def up(v):
    d = float(v)
    return d if Fraction(d) >= v else math.nextafter(d, math.inf)


def expected(curve, x, before):
    """The doubles the library's result must lie between."""
    kind, data = curve
    if kind == STEPS:
        v = steps(data[0], data[1], x, before)
        return v, v
    if kind == LINEAR:
        v, _ = linear(data, x)
        return down(v), up(v)
    v, bound = bezier(data, x)
    if bound.is_infinite():
        return -math.inf, math.inf
    b = Fraction(bound)
    return down(v - b), up(v + b)


def number(x):
    """A double in the shortest decimal that reads back to it."""
    return "-HUGE_VAL" if x == -math.inf else ("HUGE_VAL" if x == math.inf else repr(float(x)))


def render():
    lines = [
        "// SPDX-License-Identifier: MIT",
        "// Copyright (c) 2026 Sirac Ozmen",
        "//",
        "// Generated by tools/oracle/easing_oracle.py; do not edit. CSS's steps(),",
        "// linear() and cubic-bezier() worked out exactly: each case's result",
        "// lies from its low double to its high one.",
        "// clang-format off",
        "",
        "#ifndef MTWN_EASING_CASES_H",
        "#define MTWN_EASING_CASES_H",
        "",
    ]
    points = []
    easings = []
    for text, (kind, data) in EASINGS:
        keyword = next((k for k, (_, c) in KEYWORDS.items() if k == text), None)
        maker = KEYWORDS[keyword][0] if keyword else "-1"
        if kind == STEPS:
            row = (kind, data[0], data[1], (0.0, 0.0, 0.0, 0.0), 0, 0)
        elif kind == BEZIER:
            row = (kind, 0, 0, data, 0, 0)
        else:
            row = (kind, 0, 0, (0.0, 0.0, 0.0, 0.0), len(points), len(data))
            points += [(a, b, c[0]) for (a, b), c in zip(data, canonical(data))]
        easings.append((text, maker, row))
    # Each point as given, then its canonical input.
    lines.append("static const double s_cssPoints[][3] = {")
    for a, b, c in points:
        lines.append("    {%s, %s, %s}," % ("(double)NAN" if a is None else number(a), number(b),
                                            number(c)))
    lines += ["};", "", "static const CssEasing s_cssEasings[] = {"]
    for text, maker, (kind, count, position, p, first, n) in easings:
        lines.append("    {%d, %s, %d, %d, {%s}, %d, %d}, // %s" %
                     (kind, maker, count, position, ", ".join(number(v) for v in p), first, n,
                      text))
    lines += ["};", "", "static const CssEasingCase s_cssEasingCases[] = {"]
    for i, (_, curve) in enumerate(EASINGS):
        for x in inputs(curve[0] == STEPS):
            # Before 2: the same result with the flag set or not, as
            # everywhere but on a step.
            flags = [(False, 2)]
            if curve[0] == STEPS and expected(curve, x, True) != expected(curve, x, False):
                flags = [(False, 0), (True, 1)]
            for before, flag in flags:
                lo, hi = expected(curve, x, before)
                lines.append("    {%d, %s, %d, %s, %s}," % (i, number(x), flag, number(lo),
                                                           number(hi)))
    lines += ["};", "", "#endif", ""]
    return "\n".join(lines)


def main():
    text = render()
    if len(sys.argv) > 1 and sys.argv[1] == "--check":
        current = open(PATH, encoding="utf-8").read() if os.path.exists(PATH) else ""
        if current != text:
            print("test/generated/easing_cases.h is stale: run tools/oracle/easing_oracle.py")
            return 1
        print("easing cases: current")
        return 0
    with open(PATH, "w", encoding="utf-8", newline="\n") as f:
        f.write(text)
    print("wrote " + os.path.normpath(PATH))
    return 0


if __name__ == "__main__":
    sys.exit(main())
