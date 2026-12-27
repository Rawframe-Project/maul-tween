<h1 align="center">Maul Tween</h1>

<p align="center"><b>Animation where time belongs to you.</b><br>
Easing, springs, tweens and timelines you can drag, pause and replay, down to the same bit.<br>
Written in C. No dependencies. MIT.</p>

<p align="center">
<a href="https://github.com/Rawframe-Project/maul-tween/actions/workflows/ci.yml"><img src="https://github.com/Rawframe-Project/maul-tween/actions/workflows/ci.yml/badge.svg" alt="CI"></a>
<a href="https://github.com/Rawframe-Project/maul-tween/releases"><img src="https://img.shields.io/github/v/release/Rawframe-Project/maul-tween?color=ff7a1a" alt="Release"></a>
<a href="LICENSE"><img src="https://img.shields.io/github/license/Rawframe-Project/maul-tween?color=565d65" alt="License: MIT"></a>
<a href="https://scorecard.dev/viewer/?uri=github.com/Rawframe-Project/maul-tween"><img src="https://api.scorecard.dev/projects/github.com/Rawframe-Project/maul-tween/badge" alt="OpenSSF Scorecard"></a>
</p>

<p align="center"><img src="docs/media/timeline.webp" width="100%" alt="The result screen of a game above a timeline with eight named rows: panel, title, emblem, score, bars, rank, impact and button. A pointer drags the time back and forth, and the panel, the letters, the counting score, the bars and the button follow it exactly. Then the time plays: the letters rise one after another, the score counts up, the rank slams down and the button springs out."></p>

<p align="center"><a href="docs/user/getting-started.md">Get started</a> · <a href="docs/README.md">Documentation</a> · <a href="https://rawframe-project.github.io/maul-tween/api.html">API reference</a></p>

The end screen of a game, and the timeline behind it. Each row shows when a part moves, on which curve, and its value right now. A hand drags the time and everything follows; then it plays. Maul Tween gives the values, and your program draws them.

VALUES is a hash of all 26 values. On every frame a second copy that never saw the drag jumped straight to the same moment, and its hash was the same.

## See it move

<table>
<tr>
<td width="50%"><img src="docs/media/easing.webp" width="100%" alt="Eight squares race over the same distance in the same time, each with its curve beside it: linear, ease in out, quint out, expo in out, back out, elastic out, bounce out and spring."><br><b>Easing.</b> Penner's curves, every CSS easing, springs, rough curves from a seed, or your own function.</td>
<td width="50%"><img src="docs/media/springs.webp" width="100%" alt="A chain of squares chases a target that jumps to a new place every 0.4 seconds. Below, the graph of its speed bends at each jump but never breaks."><br><b>Springs.</b> Change the target halfway: the motion keeps its place and its speed, so nothing jolts.</td>
</tr>
<tr>
<td width="50%"><img src="docs/media/colors.webp" width="100%" alt="Three strips fade between red, green, violet and yellow. The sRGB strip turns dull in the middle, the Oklab strip keeps its brightness, and the OkLCh strip stays colorful all the way."><br><b>Colors.</b> Mixed as CSS mixes them. Oklab keeps the brightness even, OkLCh keeps the color strong.</td>
<td width="50%"><img src="docs/media/stagger.webp" width="100%" alt="A wall of 209 tiles flips from an hourglass to a bolt, a lock and a shield. The flips start from the center, from the first tile, from the edges and at random."><br><b>Staggers.</b> One call gives the delays for a whole row or grid: from the center, a corner, the edges, or at random.</td>
</tr>
</table>

## From a button to a machine

<img src="docs/media/vault.webp" width="100%" alt="A round steel vault door. Its wheel turns through a gear train, 24 bolts draw back one after another around the rim, and the door swings open on a room of deposit boxes. Then the time is dragged back and forth, the door following exactly, and at last everything runs backward until the door is shut.">

The same kind of timeline moves things in 3D: here the wheel, a crank for each of the 24 bolts, the seal and the hinge. It plays, is dragged by hand, and plays backward. The gears and rods follow from those angles, and Blender renders the steel.

## Any order, same bits

<img src="docs/media/any-order.webp" width="100%" alt="Three steel plates are drilled at the same time, labeled forward, backward and shuffled. The holes glow orange as they are cut and appear in a different order on each plate. All three end as the same 17-petaled pattern, with the same hash under each.">

One timeline, read at 720 moments: in order, backward, and shuffled. Each moment gives the place and the size of one hole. The three plates fill differently and end the same.

A moment of a timeline depends only on its time, never on the frames before it. That is what you need to scrub an animation in an editor, replay a match, keep two players in step, or compare a rendered frame with yesterday's.

## A slow frame loses nothing

<img src="docs/media/slow-frame.svg" width="100%" alt="The host updates at 0, 0.1 and 0.2 seconds, then one slow frame lasts until 0.7. That update gives the values of exactly 0.7 seconds, and reports that the mark at 0.5 seconds was crossed once.">

Nothing runs by itself. You give the library your time, and it tells you the values at that time and everything that was crossed since the last call. Slow motion, pause and replay are just a different clock.

Moving one value on a spring looks like this:

```c
#include "maul-tween/transition.h"

mtwnContextDef def = mtwnDefaultContextDef();
mtwnContext* context = NULL;
mtwnTargetId x = {0};
bool ok = mtwnCreateContext(&def, &context) == mtwn_success &&
          mtwnCreateTarget(context, mtwn_valueScalar, (mtwnVec4){0}, &x) == mtwn_success;

mtwnTransitionDef move = mtwnDefaultTransitionDef();
move.target = x;
move.value.x = 300.0f;             // where to go
move.kind = mtwn_transitionSpring; // from where it is, as fast as it is going
mtwnPlayerId player;
ok = ok && mtwnMakeSpringFromDuration(0.5, 0.3, &move.spring) == mtwn_success; // seconds, bounce
ok = ok && mtwnStartTransition(context, &move, &player) == mtwn_success;

// Each frame, with your own clock in nanoseconds:
mtwnVec4 value;
ok = ok && mtwnContext_Update(context, now, NULL, 0, NULL) == mtwn_success;
ok = ok && mtwnTarget_GetValue(context, x, &value) == mtwn_success; // draw it at value.x
```

To send it somewhere else, start another transition at any moment. An update's time never goes back, but a [timeline's player](docs/user/players.md) can be paused, reversed and moved to any time.

## Quick start

On Linux and macOS you need CMake 3.25 or newer, and GCC 14, Clang 19 or newer, or Apple Clang. On Ubuntu 24.04 the default GCC 13 is too old: run `sudo apt install git cmake gcc-14` and `export CC=gcc-14` first, and delete a `build` folder that GCC 13 has already configured.

```sh
git clone https://github.com/Rawframe-Project/maul-tween.git
cd maul-tween
cmake -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build
./build/sample_button
cmake --install build --prefix /path/to/prefix
```

On Windows, add `-T ClangCL` to the first `cmake` line, `--config Release` to the other two and `-C Release` to `ctest`; the sample is then `build/Release/sample_button.exe`. Visual Studio needs its component "C++ Clang tools for Windows" for that.

```cmake
find_package(maul-tween REQUIRED CONFIG)
target_link_libraries(app PRIVATE maul-tween::maul-tween)
```

It is also a pkg-config module, `maul-tween`. Your own code can be C17 or C++17. On Windows the library builds with `clang-cl`, and on the web with Emscripten; [Getting started](docs/user/getting-started.md) lists what each needs.

**Platforms:** Linux on x86-64, 32-bit x86 (with SSE2) and AArch64, macOS, Windows, and WebAssembly. CI builds and tests each.

## Maul Tween or GSAP?

[GSAP](https://github.com/greensock/GSAP/tree/3.15.0) is the animation library many people know from the web. Maul Tween's tests compare its timings, positions and staggers with the output of GSAP 3.15.0, and [the guide](docs/user/clips.md#positions) says how to port a timeline.

| Choose Maul Tween if you need | Choose GSAP if you need |
|---|---|
| Animation in a game, an engine or a native app | Animation on a web page |
| A plain C library that hands you values to draw | A library that sets styles, SVG and the DOM for you |
| The same bits on every platform | Ready plugins for scrolling, morphing and text |

## What is inside

- **Transitions**: one call moves a value to a new one, eased, on a spring, or coasting to a stop.
- **Timelines**: tracks inside timelines inside timelines, with labels, repeats and the timing rules of the browsers' Web Animations.
- **Players**: play, pause, reverse, seek and change speed, and layer one animation over another by weight.
- **Events**: records you read when you like, never callbacks. Every crossing is counted, however far time moved, and a full queue says how many records it dropped.
- **Touch**: flings that slow down, land on a page or bounce at the end, the rubber band, punch and shake.
- **Values**: numbers, vectors, colors, angles, rotations, integers, sizes by ratio, smooth zoom and pan, and paths at constant speed.
- **Reduced motion**: one switch finishes every movement that has an end, and keeps what you mark as essential.
- **Memory**: from your own allocator, in one block for the context and one for each clip you make. An update allocates nothing.
- **Threads**: the library starts none, and can spread its work over your own task system.

Curves, springs and colors also work alone, with no setup at all.

## Learn more

[Easing](docs/user/easing.md) · [Springs](docs/user/physics.md) · [Values and paths](docs/user/values.md) · [Transitions](docs/user/transitions.md) · [Timelines](docs/user/clips.md) · [Players and events](docs/user/players.md) · [How it works](docs/internals/overview.md) · [Developing it](docs/operations/development.md) · [Changelog](CHANGELOG.md)

Maul Tween belongs to the Maul family of standalone C libraries, which share one set of conventions. [Maul2D](https://github.com/Rawframe-Project/maul2d) makes the same promise for physics.

## Stable API

Maul Tween is at 1.x and stays there: a program that builds against one release builds against every later one and [means the same](docs/user/getting-started.md#compatibility). The [changelog](CHANGELOG.md) says when a release changes any bit of a result.

## Contributing

Issues are welcome. Pull requests are accepted for issues a maintainer has approved; see [CONTRIBUTING.md](https://github.com/Rawframe-Project/.github/blob/main/CONTRIBUTING.md). Maul Tween is developed with AI coding agents, directed and reviewed by its maintainers; outside contributions follow the [AI policy](https://github.com/Rawframe-Project/.github/blob/main/AI_POLICY.md).

## License

Maul Tween is under the [MIT license](LICENSE). Parts of it are altered from other projects' code and stay under those projects' licenses too. Each file says at its top what is theirs and what is ours:

- Penner's curves follow [Robert Penner's easing equations](http://robertpenner.com/easing/), copyright 2001 Robert Penner, under the [MIT license](LICENSES/MIT-penner-easing.txt).
- The polynomial of `cubic-bezier()` follows [WebKit](https://github.com/WebKit/WebKit)'s `UnitBezier`, copyright 2008 Apple Inc., under the [BSD 2-Clause license](LICENSES/BSD-2-Clause-webkit-unitbezier.txt).
- The color conversions and their matrices follow the sample code of [CSS Color 4](https://www.w3.org/TR/css-color-4/), copyright 2025 World Wide Web Consortium, under the [W3C Software and Document License](LICENSES/W3C-2023-css-color-4.txt).
- Catmull-Rom segments follow [three.js](https://github.com/mrdoob/three.js), copyright 2010-2026 three.js authors, under the [MIT license](LICENSES/MIT-threejs.txt).
- Monotone segments follow [d3-shape](https://github.com/d3/d3-shape), copyright 2010-2022 Mike Bostock, under the [ISC license](LICENSES/ISC-d3-shape.txt).
- A stagger's random order draws as Daniel Lemire's [FastShuffleExperiments](https://github.com/lemire/FastShuffleExperiments) does, under the [Apache License 2.0](LICENSES/Apache-2.0-fastshuffleexperiments.txt).
- The logarithm, the sine and the cosine follow [fdlibm](https://www.netlib.org/fdlibm/), copyright 1993 Sun Microsystems, Inc., under [its license](LICENSES/SunPro-fdlibm.txt).

If you pass the library on, as source or inside a program, pass on `LICENSE` and the texts in [LICENSES/](LICENSES) with it. An installed package has them all in `share/licenses/maul-tween/`.
