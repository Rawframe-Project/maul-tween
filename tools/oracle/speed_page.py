#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sirac Ozmen
#
# Speed against GSAP and the browser's Web Animations, on the work
# bench/bench_main.c times for Maul Tween, run in the pinned Chromium:
#
# - tweens: 64,000 numbers from 0 to 100 over a second, eased quad out,
#   each update 8 ms on (wrapping at 0.8 s), the best of 50 updates;
# - clips: 1,000 timelines repeating every second, each of four tracks
#   from 0 to 100 + k and back over three keyframes eased quad out, each
#   update 16 ms on, the best of 50; in step, and spread, each player
#   1 ms on from the one before, so Maul Tween shares no sample between
#   them.
#
# GSAP 3.15.0 (the rivals' pinned tarball) renders its tweens and
# timelines in a paused timeline seeked to each update's time, writing
# each number. Web Animations has no number to write without an element,
# so each animation is an effect without a target, in an animation with
# no timeline, seeked to the time, whose getComputedTiming() gives the
# eased progress, and the page computes the number from it; quad out is
# cubic-bezier(0.5, 1, 0.89, 1), the curve usually given for it, and the
# clips' keyframes are the page's own two segments. Each
# update's time is the mean of as many run back to back as take 2 ms, so
# the browser's coarse clock still resolves it.
#
#   tools/oracle/speed_page.py write DIR
#   tools/oracle/run-in-container.sh chromium DIR/speed.html > TEXT
#   taskset -c 2 out/linux-gcc-14/maul-tween_bench > BENCH
#   tools/oracle/speed_page.py report TEXT BENCH
#
# write leaves DIR/speed.html and GSAP's script beside it, taken from the
# tarball run-in-container.sh fetch checked. report prints each side's
# milliseconds an update and their ratios to Maul Tween's, a Release
# build's on one core. Timings are never a CI gate; this runs by hand
# (docs/operations/development.md#benchmarks).

import base64
import hashlib
import io
import json
import os
import sys
import tarfile

FETCHED = os.environ.get("MTWN_RIVALS_DIR", os.path.join(os.environ.get("TMPDIR", "/tmp"),
                                                         "mtwn-rivals"))
GSAP = "gsap-3.15.0.tgz"
# tools/oracle/rivals.mjs's pinned integrity of that tarball.
GSAP_SHA512 = ("dMW4CWBTUK1AEEDeZc1g4xpPGIrSf9fJF960qbTZmN/"
               "QwZIWY5wgliS6JWl9/25fpTGJrMRtSjGtOmPnfjZB+A==")

PAGE = """<!doctype html>
<meta charset="utf-8">
<title>Speed</title>
<pre id="out"></pre>
<script src="gsap.min.js"></script>
<script>
const TWEENS = 64000, PLAYERS = 1000, TRACKS = 4, UPDATES = 50;
gsap.ticker.sleep();
// Quad out as a browser eases it natively: the cubic Bezier usually
// given for it. linear() through points of the curve costs Chromium some
// 7 us a sample, against under 1 us for this.
const quadOut = "cubic-bezier(0.5, 1, 0.89, 1)";
const results = {};
function best(update, step, wrap) {
  // The best of UPDATES updates, each timed over as many run back to
  // back as take 2 ms, so the coarse clock still resolves it. Time wraps
  // at wrap, so tweens never end.
  let k = 0, fastest = Infinity;
  const time = () => (++k * step) % wrap;
  update(0);
  for (let u = 0; u < UPDATES; ++u) {
    let runs = 0, took = 0;
    const start = performance.now();
    do {
      update(time());
      ++runs;
      took = performance.now() - start;
    } while (took < 2);
    fastest = Math.min(fastest, took / runs);
  }
  return fastest;
}
let sink = 0;
{
  const timeline = gsap.timeline({paused: true});
  const targets = [];
  for (let i = 0; i < TWEENS; ++i) {
    const target = {v: 0};
    targets.push(target);
    timeline.add(gsap.to(target, {v: 100, duration: 1, ease: "power1.out", lazy: false,
                                  immediateRender: false}), 0);
  }
  results.gsapTweens = best((t) => { timeline.time(t); sink += targets[7].v; }, 0.008, 0.8);
}
{
  const effects = [], animations = [], values = new Float64Array(TWEENS);
  for (let i = 0; i < TWEENS; ++i) {
    const effect = new KeyframeEffect(null, null, {duration: 1000, easing: quadOut, fill: "both"});
    effects.push(effect);
    animations.push(new Animation(effect, null));
  }
  results.waTweens = best((t) => {
    for (let i = 0; i < TWEENS; ++i) {
      animations[i].currentTime = t * 1000;
      values[i] = 100 * effects[i].getComputedTiming().progress;
    }
    sink += values[7];
  }, 0.008, 0.8);
}
// The clips in step, and spread: player p 1 ms on from player p - 1.
for (const [name, apart] of [["Clips", 0], ["Spread", 0.001]]) {
  const master = gsap.timeline({paused: true});
  const targets = [];
  for (let p = 0; p < PLAYERS; ++p) {
    const loop = gsap.timeline({repeat: -1});
    for (let k = 0; k < TRACKS; ++k) {
      const target = {v: 0};
      targets.push(target);
      loop.add(gsap.to(target, {v: 100 + k, duration: 0.5, ease: "power1.out", lazy: false,
                                immediateRender: false}), 0);
      loop.add(gsap.to(target, {v: 0, duration: 0.5, ease: "power1.out", lazy: false,
                                immediateRender: false}), 0.5);
    }
    master.add(loop, p * apart);
  }
  results["gsap" + name] = best((t) => { master.time(t + 1); sink += targets[5].v; }, 0.016, 1e9);
  const effects = [], animations = [], values = new Float64Array(PLAYERS * TRACKS);
  for (let i = 0; i < PLAYERS * TRACKS; ++i) {
    const effect = new KeyframeEffect(null, null, {duration: 1000, iterations: Infinity,
                                                   fill: "both"});
    effects.push(effect);
    animations.push(new Animation(effect, null));
  }
  // Each track's two segments, eased quad out, from its effect's progress.
  results["wa" + name] = best((t) => {
    for (let i = 0; i < PLAYERS * TRACKS; ++i) {
      animations[i].currentTime = (t + Math.floor(i / TRACKS) * apart) * 1000;
      const p = effects[i].getComputedTiming().progress;
      const top = 100 + (i % TRACKS);
      const half = p < 0.5 ? p * 2 : p * 2 - 1;
      const eased = 1 - (1 - half) * (1 - half);
      values[i] = p < 0.5 ? top * eased : top * (1 - eased);
    }
    sink += values[5];
  }, 0.016, 1e9);
}
results.sink = sink;
document.getElementById("out").textContent = "DONE 1\\n" + JSON.stringify(results);
</script>
"""


def write(folder):
    path = os.path.join(FETCHED, GSAP)
    data = open(path, "rb").read()
    digest = base64.b64encode(hashlib.sha512(data).digest()).decode()
    if digest != GSAP_SHA512:
        sys.exit("speed_page: %s is not the pinned tarball; run run-in-container.sh fetch" % path)
    with tarfile.open(fileobj=io.BytesIO(data)) as tar:
        script = tar.extractfile("package/dist/gsap.min.js").read()
    os.makedirs(folder, exist_ok=True)
    with open(os.path.join(folder, "gsap.min.js"), "wb") as out:
        out.write(script)
    with open(os.path.join(folder, "speed.html"), "w", encoding="utf-8", newline="\n") as out:
        out.write(PAGE)
    print("speed_page: %s" % os.path.join(folder, "speed.html"))


def bench_value(text, name):
    for line in text.splitlines():
        if line.startswith(name + " "):
            return float(line[len(name):].split()[0])
    sys.exit("speed_page: no %s in the bench output" % name)


def report(page_path, bench_path):
    lines = open(page_path, encoding="utf-8").read().splitlines()
    page = json.loads(next(line for line in lines if line.startswith("{")))
    bench = open(bench_path, encoding="utf-8").read()
    rows = [("tweens", "update 64,000 transitions", page["gsapTweens"], page["waTweens"]),
            ("clips", "update 1,000 clip players", page["gsapClips"], page["waClips"]),
            ("spread", "update 1,000, spread 1 ms apart", page["gsapSpread"], page["waSpread"])]
    print("%-8s %14s %14s %14s %10s %10s" % ("work", "Maul Tween ms", "GSAP ms", "WAAPI ms",
                                               "GSAP /", "WAAPI /"))
    for work, name, gsap, waapi in rows:
        ours = bench_value(bench, name)
        print("%-8s %14.3f %14.3f %14.3f %10.1f %10.1f" % (work, ours, gsap, waapi, gsap / ours,
                                                          waapi / ours))


def main():
    if len(sys.argv) == 3 and sys.argv[1] == "write":
        write(sys.argv[2])
    elif len(sys.argv) == 4 and sys.argv[1] == "report":
        report(sys.argv[2], sys.argv[3])
    else:
        sys.exit("usage: speed_page.py write DIR | report TEXT BENCH")


if __name__ == "__main__":
    main()
