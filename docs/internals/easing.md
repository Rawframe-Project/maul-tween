# Easing

An easing maps a timing's progress to eased progress. This page explains the easing value, how curves land exactly on their ends, the cubic-bezier solver, and how sampling and the `linear()` fit stay bounded.

## One value type

`mtwnEasing` is a plain value: a kind, a mode and the kind's parameters, precomputed by its maker where that saves work per sample. Makers validate and return a status, one maker per family of parameters, and `mtwnSampleEasing` samples with no status, so a timing or a track can hold an easing and sample it every frame with nothing to check. What an easing references (a host function's context, `linear()` points) stays the host's.

One mode applies to every kind: in is the curve as defined, out its reflection `1 - f(1 - p)`, in-out and out-in the reflected halves. Each kind has one native curve ([`src/easing.c`](../../src/easing.c)): Penner's in curve for most, the out curve for elastic and bounce, which GSAP and Penner define by it, and CSS's curves from [`src/css_easing.c`](../../src/css_easing.c). The modes are reflections of the native curve, taken so each half lands where the other starts.

## Exact ends

A curve `g` not exact at both ends is used as `(g(p) - g(0)) / (g(1) - g(0))`, with `g(0)` and `g(1)` computed when the easing is made by the same code that samples it. IEEE arithmetic then gives exactly 0 and 1 at the ends with no special case. A rival that misses 1 by a little and sets it there (GSAP's and tween.js's elastic miss by up to `a 2^-10`, `a` the amplitude) jumps at the end; this one does not. An integer power that is exact already skips the division, giving the same bits, and runs inline in the update.

## Elastic below an amplitude of 1

The out curve is `1 + a 2^(-10 x) sin((x - c) 2 pi / P)`. It starts at 0 only if `sin(2 pi c / P) = 1 / a`, which no `c` gives for `a` below 1: the curve would begin with a jump. So the sine keeps an amplitude of 1, where the curve is `1 - 2^(-10 x) cos(2 pi x / P)`, and only the period is left to make the swing smaller. Half a period in, the curve is `2^(-5 P)` above 1. An amplitude is there to scale that, and `a 2^(-5 P)` is `2^(-5 P')` with `P' = P - log2(a) / 5`, so the period becomes `P'`. It is `P` at `a = 1`, so the curves on both sides of 1 meet; it grows as `a` falls, without overflowing for the smallest double; and the curve passes 1 a quarter of a period in, so from `P' = 4` on it only rises.

## Cubic bezier

CSS's `cubic-bezier()` needs `t` for `x(t) = x`. Newton's method from `t = x` converges fast but can leave `[0, 1]` or stall where the slope is near 0; bisection is safe but slow. The solver keeps a bracket every step narrows and takes the Newton step only when it stays inside and the slope is positive, bisecting otherwise. It stops when the error in `x` is at most 1e-14 or the bracket is under 2^-52, after at most 64 steps. The stop is a comparison, so the steps taken, and the bits, are the same everywhere. 0 and 1 map exactly to 0 and 1, and inputs outside `[0, 1]` extend along the end tangents, as CSS Easing Level 2 specifies.

## Steps and `linear()`

`steps()` follows CSS's algorithm with its before flag: in a timing's before phase, a progress landing exactly on a step takes the step below. The flag is part of `mtwnSampleEasing` because the timing model computes it; a curve sampled alone passes `false`.

The algorithm is CSS Easing Level 1's (§2.3.1, [step-easing-algo](https://www.w3.org/TR/css-easing-1/#step-easing-algo)), read in doubles as browsers read it: the input times the steps is rounded once, then floored, then a jump at the start adds one. So k/n's nearest double lands on step k, as a host writing a step at a third of the way expects, even where that double lies just below k/n: 0.3333333333333333 × 3 rounds to 1, so `steps(3, jump-end)` gives 1/3 there. With the before flag, the double just above k/n is taken as on the step too and gives the step below. On `tools/oracle/easing_oracle.py`'s grid, 68 of its 2704 step cases would fall on the other side of a step if the product were taken exactly; computing it so would move those results and part from every browser, so the library keeps the reading browsers have. The Editor's Draft of Level 2 (23 February 2026, §2.3.2) rewrites the algorithm with exact half-open intervals and says "If the before flag is true, return 0", which conflicts with Level 1, with Web Animations' use of the flag and with browsers, where `steps(n, jump-start)` filled backwards shows 1/n; the library stays with Level 1.

`linear()` canonicalizes its points as CSS does, in the caller's array: a missing first input is 0 and a missing last one 1 or the largest before it, an input below an earlier one is raised to it, and runs of missing inputs spread evenly. A sample finds its segment by binary search. Each difference and the product are carried with their exact errors (Knuth's sum and Dekker's product, by Veltkamp's split) and the share with its remainder, so only the last sum rounds. The terms still rounded or dropped are a few u^2 of the product (u = 2^-53), so a sample is within half an ulp of the exact interpolation plus those: correctly rounded unless the line nearly cancels there, where the product is some 2^50 times the result or more, and then off by those terms, 2/3 ulp for points (0, -0x1.5555555555556p-2) and (3, 0x1.5555555555555p-1) at 1. Rounded step by step, a line crossing 0 cancelled far worse: `linear(-0.3, 0.7)` gave 0 at 0.3 where its value is just below 0. Past 2^500 in magnitude, where the split would overflow, a sample is rounded step by step.

A rough easing is `linear()` through seeded points rather than a kind evaluated from the seed at each progress, so it has the modes, the monotonicity rule and the fit of `linear()` already. Its inner points are stratified, the k-th of m at an input drawn in `[k/m, (k+1)/m)` by SplitMix64 of the seed, so they come in order without a sort and never meet in a jump, where GSAP's sorted uniform draws can.

## Monotonic easings

A timeline's easing shapes its children's time, which must never run back inside a forward play: a crossing count assumes each iteration's child time moves one way. `mtwnIsEasingMonotonic` answers from the kind alone: linear, power, sine, expo, circ and steps always; a cubic bezier with both `y` in `[0, 1]`; `linear()` whose outputs never decrease; never back, elastic, bounce, a spring or a host function, which the library cannot inspect.

The answer is about the curve; the crossings need the samples, bit for bit, to never decrease: the count of crossings between two times is the count reached at the later less the count at the earlier, which a child time that dips makes negative: an assertion in `src/crossing.c` traps on it, and without assertions the rise after the dip crosses a mark there again.

- Linear, power, sine, expo and steps sample that way already, each step a rounding of a value moving one way.
- A `linear()` segment's sample, `a + share (b - a)`, moves one way inside the segment, but the difference is rounded, so near a share of 1 the sum can land an ulp past `b`, and the next segment starts at `b` exactly ([`src/css_easing.c`](../../src/css_easing.c)). Inside a segment the sample is held at `b` where it would pass it, so the curve meets each point at its output.
- Circ's `1 - x^2` and `2x - x^2` are formed so that each step is too ([`src/easing.c`](../../src/easing.c), with the argument): `1 - x x` and `2x - x x` below 1/2, `(1 - x)(1 + x)` and `1 - (1 - x)^2` from it, where `1 - x` is exact. Each product of two factors moving apart, rounded each on its own, had stepped an ulp the wrong way.
- A cubic bezier's solver stops within 1e-14 in `x` and rounds `y(t)`, so neither is monotone in the progress; a timeline samples it another way (`mtwnSampleMonotoneCubicBezier` in [`src/timeline_easing.c`](../../src/timeline_easing.c), which only the clips link). `t` is the result of a bisection over the grid `K 2^-52` testing `x(t) <= p`: with fixed midpoints, a larger `p` passes every test a smaller one did, so its `K` is never smaller, whatever the rounding. The value is the largest double reached by that `K`, a double `v` being reached when the bisection testing `y(t) < v` ends before it, which never moves down as `K` grows. Both bisections skip the tests the evaluation's error bound decides (below a `K` whose value is clearly short, above one clearly past), so each costs a handful of evaluations about Newton's guess and gives the full bisection's bits, which `test/test_timeline_easing.c` checks. A sample costs about ten times the solver's, so keyframes, transitions and `mtwnSampleEasing` keep the solver.

## Checked against CSS

`tools/oracle/easing_oracle.py` works `steps()`, `linear()` and `cubic-bezier()` out again from CSS Easing Level 2's text, on progress from 0 to 1 (on 1/32, at k/n and the doubles beside it), and writes where each result must lie into `test/generated/easing_cases.h`, which `test/test_easing.c` checks:

- `steps()` to the bit, with and without the before flag: the text's algorithm run in doubles, the input times the steps rounded once, as the library and browsers compute it.
- `linear()`'s canonical points to the bit, a run's inputs spread as `previous + (next - previous) (j / gaps)`, and each sample one of the two doubles around the exact rational interpolation between them.
- A cubic bezier within `1e-14 |dy/dx| + 2^-52 |dy/dt|` of the curve solved in 60-digit decimals, plus eight half ulps of its largest term for evaluating `y`: what the solver's stop allows.

`tools/oracle/easing_page.py` runs the same easings through Chromium's `getComputedTiming()` in the nightly `chromium` job and compares them with the oracle at the browser's own input, so a misreading the oracle shared with the library would show there. Chromium agrees to the bit on `steps()` but in one place: for `jump-start` and `jump-both` it adds the jump before the floor, where Level 1's §2.3.1 floors first, so a double just below a step, whose product rounds onto an integer in that sum, jumps a step early; Chromium is wrong there in either reading, and those cases are counted apart. Its `linear()`, rounded step by step, stays within the bound of that, `6 u |product| + u |result|` (u = 2^-53), and its beziers within the bound for its own stop, 1e-7 in `x`.

## Sampling and the fit

`mtwnFitLinearEasing` is Ramer, Douglas and Peucker's simplification on the continuous curve ([`src/sample.c`](../../src/sample.c)): a segment whose chord misses the curve by more than the tolerance at one of its 32 probes splits at its worst probe, depth first, so points come out in order. The split is kept within the segment's middle probes, from 5/33 to 28/33, so every child is at most 28/33 of its parent and the pending segments fit a fixed stack: nothing is allocated. A segment narrower than 2^-24 is kept as it is, so a jump in a host function ends. The fit makes at most `MTWN_MAX_FIT_POINTS` points, so a tolerance the curve cannot meet costs at most about twice that many segments of 32 probes, not 10^8 points.

## Traps

- The before flag changes only curves that jump at their start; a new curve kind that jumps must read it.
- The rival tests hold each curve to a bound derived from the definitions, not fitted to the results: 2^-51 where the curves are defined alike, `a (1 + a) 2^-10 / (1 - a 2^-10)` for elastic, 2^-10 for expo against Penner's and 2^-7 against GSAP 3's own blend. A change that needs a looser bound has changed the curve.
