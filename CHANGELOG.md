# Changelog

All notable changes to this project are recorded here, grouped as
Added, Changed, Fixed, Removed and Security. The project uses
[Semantic Versioning](https://semver.org/). From 1.0.0 every release of
1 keeps the API across 1.y and the ABI within a minor version; a context def
built against another minor version's headers is refused with
`mtwn_errorVersion`. Before 1.0.0, any release could change both.

## [1.4.0](https://github.com/Rawframe-Project/maul-tween/compare/v1.3.2...v1.4.0) (2026-12-27)

This release names the projects whose code parts of the library follow, brings their license texts, and replaces a rule that came from GSAP's source ([#402](https://github.com/Rawframe-Project/maul-tween/issues/402)).

- **Results change for one input.** An elastic easing with an amplitude below 1 gives another curve. Every other value, velocity and event record is the same bits.
- **If you pass the library on,** as source or inside a program, pass on `LICENSE` and the seven texts in `LICENSES/` with it. That goes for every earlier release too: they hold the same code without the texts, and these texts fit them.

The API is unchanged. As in every minor release, `MTWN_ABI_VERSION` and the shared library's SOVERSION move to 1.4, so a program built against 1.3's headers is refused with `mtwn_errorVersion` and must be rebuilt.

### Changed

- `mtwnMakeElasticEasing` with an amplitude `a` below 1 is amplitude 1 with the period `P - log2(a) / 5`; it was the period `P / a`. The curve swings past 1 by less the smaller the amplitude, and from a period of 4 on it only rises. The old rule came from GSAP's source, which is not open source; the easing guide and the header give the new one and its reason ([#404](https://github.com/Rawframe-Project/maul-tween/pull/404)).
  - **Who sees it.** Hosts that make an elastic with an amplitude below 1, in any mode. With amplitude 0.5 and period 0.3 the period used is 0.5 instead of 0.6; with amplitude 0.1 it is 0.96 instead of 3. To keep the old curve, pass amplitude 1 and the period `P / a`.
  - The shortest period, 2^-10, is still asked of the period the curve uses, so some elastics refused before are taken now, such as amplitude 0.5 with a period of 2^-12, and the smallest amplitudes with long periods. None that was taken is refused.

### Added

- `LICENSES/` holds the texts of Robert Penner's easing equations, WebKit, CSS Color 4, three.js, d3-shape, Daniel Lemire's FastShuffleExperiments and fdlibm. `cmake --install` puts them and `LICENSE` in `share/licenses/maul-tween/`, where no earlier package had any license text ([#403](https://github.com/Rawframe-Project/maul-tween/pull/403)).

### Fixed

- Every file that follows another project's code says so at its top, with that project's copyright line and license, and what is theirs and what is ours. The README and the overview list them. No result changes with this ([#403](https://github.com/Rawframe-Project/maul-tween/pull/403)).

## [1.3.2](https://github.com/Rawframe-Project/maul-tween/compare/v1.3.1...v1.3.2) (2026-12-26)

This release fixes four results that broke what the headers promise: three where two finite numbers lie so far apart that their difference passes the doubles, and a color track's refusal that wrote its mixes ([#396](https://github.com/Rawframe-Project/maul-tween/pull/396)). The API and the ABI are unchanged.

### Changed

- Results change only where the difference of two finite inputs, outputs or angles passes the largest double, about 1.8e308. Every other value, velocity and event record is the same bits.
  - **Who sees it.** Hosts that give `mtwnMakeLinearPointsEasing`, `mtwnFitLinearEasing` or `mtwnMixAngle` numbers of opposite signs near the ends of the doubles' range. Angle tracks and transitions hold floats, so none of theirs change.
- The clips guide says when a stagger's offsets fall below its start: with an easing that goes below 0, such as a back or elastic in, whatever the spacing's sign. A transition refuses such an offset as its delay ([#394](https://github.com/Rawframe-Project/maul-tween/pull/394)).
- The players guide and the headers say when a control shows: a seek, a sweep, a finish or a cancel changes the player at once, and its targets at the next update, which may come at the same host time. The guide had said "at once" for all of it; the behavior is the same as before ([#400](https://github.com/Rawframe-Project/maul-tween/pull/400)).
- Getting started gives the commands for Windows, with `-T ClangCL`; a plain `cmake -B build` picks MSVC's `cl` there, which the build refuses. The preset `windows-clang-cl`, which makes warnings errors, is for work on the library ([#400](https://github.com/Rawframe-Project/maul-tween/pull/400)).

### Fixed

- `mtwnMakeLinearPointsEasing` spreads the points without inputs evenly between neighbors that far apart. It gave them infinite inputs, so the easing was flat and a transition or a clip refused it ([#396](https://github.com/Rawframe-Project/maul-tween/pull/396)).
- `mtwnFitLinearEasing` refuses a host easing that is infinite between two ends that far apart. It returned `mtwn_success` with two points that do not fit it. A straight line between such ends is now fitted by those two points alone ([#396](https://github.com/Rawframe-Project/maul-tween/pull/396)).
- `mtwnMixAngle` between angles that far apart gives the end exactly at progress 1 and a finite angle from 0 to 1, with no turn added. It gave NaN or an infinity ([#396](https://github.com/Rawframe-Project/maul-tween/pull/396)).
- `mtwnMakeTrack` leaves `mixesOut` as it was when it refuses a color's alpha outside 0 to 1. For the third keyframe or a later one it had already written the mixes before it ([#396](https://github.com/Rawframe-Project/maul-tween/pull/396)).

## [1.3.1](https://github.com/Rawframe-Project/maul-tween/compare/v1.3.0...v1.3.1) (2026-12-05)

This release fixes the order of a node's start and end records where it is passed over at one time, which 1.3.0 got wrong ([#390](https://github.com/Rawframe-Project/maul-tween/pull/390)). No value, velocity, count or time changes. The API and the ABI are unchanged.

### Changed

- Event records change order for these hosts only, and every other result is the same bits.
  - **Passed over at one time.** A node that lasts can be entered and left at one time. This happens under a timeline eased by `steps()` whose jump passes over it, and for a node whose start and end are one double apart (a short node far out in time). Such a node now gives its `mtwn_eventStart` record before its `mtwn_eventEnd`, either way. 1.3.0 gave its end first, so a host that keeps what is active from the records saw it active after it was passed. Crossed backwards, 1.2 gave its end first too.
  - **Wraps and turns** keep 1.3.0's order: where a pass of a looping parent ends and the next begins, or an alternating parent turns, the end still comes first.
  - **Who sees it.** Hosts whose clips pass over a node that lasts at one time, in either direction. Those that replay or compare frames across versions see these records' order change.
  - **Cost.** Counted by callgrind against 1.3.0, the bench's 1,000 clip players update with 0.35% more instructions when spread 1 ms apart in a context that makes event records, 0.002% more in step, and the same in a context that makes none. Code that links clips grows by 0.8 kB ([#390](https://github.com/Rawframe-Project/maul-tween/pull/390)).
- The players guide states the rule: a node's start and end at one time follow from the state it was in just before ([#390](https://github.com/Rawframe-Project/maul-tween/pull/390)).

### Fixed

- A node that lasts but is passed over at one time records its start before its end, as the players guide promises, so the later record is the state it is in ([#390](https://github.com/Rawframe-Project/maul-tween/pull/390), [#389](https://github.com/Rawframe-Project/maul-tween/issues/389)).

## [1.3.0](https://github.com/Rawframe-Project/maul-tween/compare/v1.2.1...v1.3.0) (2026-12-05)

This release changes one thing: the order of event records at one time. A node that is left and entered at one time now records its end before its next start, so a host that keeps what is active from the records ends the update with it active ([#386](https://github.com/Rawframe-Project/maul-tween/pull/386)). No value, velocity, count or time changes. The API is unchanged. As in every minor release, `MTWN_ABI_VERSION` and the shared library's SOVERSION move to 1.3, so a program built against 1.2's headers is refused with `mtwn_errorVersion` and must be rebuilt.

### Changed

- Event records change order for these hosts only, and every other result is the same bits.
  - **Loops and turns.** A node is left and entered at one time where a pass of a looping parent ends and the next begins, where an alternating parent turns, and where a player runs back over either. This covers tracks, timelines and spans. Such a node now gives its `mtwn_eventEnd` record before its `mtwn_eventStart`. It gave the start first, so a host that set a span or a track active on its start and inactive on its end saw it inactive after the update, though it was playing.
  - **Zero-duration nodes.** A node of no duration, entered and left at one time, gives its start before its end both ways. Crossed backwards, it gave its end first.
  - **Who sees it.** Hosts with looping or alternating timelines, and hosts that cross zero-duration nodes backwards. Those that replay or compare frames across versions see these records' order change.
  - **Cost.** Counted by callgrind against 1.2.1, the bench's 1,000 clip players update with 0.32% more instructions when spread 1 ms apart in a context that makes event records, 0.003% more in step, and the same in a context that makes none. Code that links clips grows by 0.3 kB ([#386](https://github.com/Rawframe-Project/maul-tween/pull/386)).
- The players guide states the record order at one time. It also says where spans differ from Unreal's animation notify states: no record each update, a seek ends and begins none, and a span over a loop's seam is ended and begun again. The clips guide says where `fromUnderlying` differs from Web Animations' implicit keyframes: the first keyframe's easing shapes the fade, and only the first keyframe is implicit ([#386](https://github.com/Rawframe-Project/maul-tween/pull/386), [#387](https://github.com/Rawframe-Project/maul-tween/pull/387)).

## [1.2.1](https://github.com/Rawframe-Project/maul-tween/compare/v1.2.0...v1.2.1) (2026-12-05)

This release makes clip players do less work in each update, with every result the same bits and every clip taking the clip storage it took in 1.2.0 ([#380](https://github.com/Rawframe-Project/maul-tween/pull/380), [#383](https://github.com/Rawframe-Project/maul-tween/pull/383)). The API and the ABI are unchanged.

### Changed

- A clip track decides when it is added whether it may leave its target's velocity to be worked out when read (a number's, not an integer's, and not one fading in from what lies under it), where each update decided it again for every track it sampled. Counted by callgrind against 1.2.0, the bench's 1,000 clip players update with 2.0% fewer instructions in step, 0.2% fewer spread 1 ms apart and 0.3% fewer spread in a context that makes no event records. A clip node keeps its kind in a byte to make room for the decision, so `mtwnContext_GetClipBytes` gives 1.2.0's numbers ([#380](https://github.com/Rawframe-Project/maul-tween/pull/380), [#383](https://github.com/Rawframe-Project/maul-tween/pull/383)).

## [1.2.0](https://github.com/Rawframe-Project/maul-tween/compare/v1.1.4...v1.2.0) (2026-12-04)

This release adds two things clips lacked: a track that starts from whatever its target shows, as Web Animations' implicit first keyframe and an editor's capture blend do ([#367](https://github.com/Rawframe-Project/maul-tween/pull/367)), and spans, keyed intervals that give start and end records, as animation notify states do ([#371](https://github.com/Rawframe-Project/maul-tween/pull/371)). Every result of a call that existed before is the same bits. Two public structs gain a field, so the binary interface changes: a program built against 1.1's headers is refused with `mtwn_errorVersion` and must be rebuilt.

### Added

- `mtwnClipTrackDef.fromUnderlying`: over its first segment the track holds its second keyframe's value and fades in over what lies under it in its target (the base, or what players made before it wrote this update). Its binding's weight is scaled by the first keyframe's easing of the segment's progress, kept from 0 to 1. Its velocity takes in the moving weight. It needs a linear first segment and a second that is neither Catmull-Rom nor monotone, and it cannot be constant speed or incremental; `mtwnClip_AddTrack` refuses the rest as misuse. `mtwnClipTrack.fromUnderlying` reads it back ([#367](https://github.com/Rawframe-Project/maul-tween/pull/367)).
- `mtwnClip_AddSpan` adds a span (`mtwn_nodeSpan`): an interval placed as a mark is. Each time playback crosses its start or its end, either way, it gives a `mtwn_eventStart` or `mtwn_eventEnd` record with the host's key in `mtwnEvent.key`, counted exactly as a track's records are. Like a mark, it is not a previous child and does not lengthen its parent. A duration that is not above 0 and finite is refused as misuse. `mtwnClip_GetNode` reads a span's kind, start, end, key and duration ([#371](https://github.com/Rawframe-Project/maul-tween/pull/371)).

### Changed

- The binary interface: `mtwnClipTrackDef` and `mtwnClipTrack` each gain a field, so `MTWN_ABI_VERSION` and the shared library's SOVERSION move to 1.2. A context with task groups takes 8 bytes more for each track result it can stage ([#367](https://github.com/Rawframe-Project/maul-tween/pull/367)).
- Clip players that use neither feature update with up to about 1% more instructions, for the checks the fade adds ([#367](https://github.com/Rawframe-Project/maul-tween/pull/367)).

## [1.1.4](https://github.com/Rawframe-Project/maul-tween/compare/v1.1.3...v1.1.4) (2026-11-29)

This release makes `mtwnClipPlayer_Sweep` on an idle player cross what lies at the time it reaches, as its header promised and as `mtwnClipPlayer_Finish` already did, where it jumped instead ([#363](https://github.com/Rawframe-Project/maul-tween/pull/363)). Clip players that share no samples update about 7% faster again in a context that makes event records, with every result the same bits and no more memory ([#361](https://github.com/Rawframe-Project/maul-tween/pull/361)). The API and the ABI are unchanged.

### Changed

- Event records change for these hosts only; every other result is the same bits: a host that calls `mtwnClipPlayer_Sweep` on an idle player, one canceled for instance, gets the records of what lies at the time reached (starts, ends and marks exactly there) instead of one seek record. No value or velocity changes. Hosts that replay or compare frames across versions see these records change ([#363](https://github.com/Rawframe-Project/maul-tween/pull/363)).
- A clip player's sweep of events takes its first two timelines' times at its start from its sweep before, where its time did not jump, instead of working them out again: 1,000 players of the bench's clip spread 1 ms apart update in 0.201 ms where they took 0.215 ms, and 20,000 in 4.17 ms where they took 4.57 ms; those in step as before. A context's memory is the same ([#361](https://github.com/Rawframe-Project/maul-tween/pull/361)).

### Fixed

- `mtwnClipPlayer_Sweep` on an idle player crosses what lies at the time it reaches, as a first update does ([#363](https://github.com/Rawframe-Project/maul-tween/pull/363)). It was sent to a jump, which left a seek record and crossed nothing, so a mark exactly at the sweep's target was never recorded; `mtwnClipPlayer_Finish` on an idle player already swept.

## [1.1.3](https://github.com/Rawframe-Project/maul-tween/compare/v1.1.2...v1.1.3) (2026-11-29)

This release rounds a `linear()` sample once, so it is correctly rounded unless its line nearly cancels there; where the line crosses 0 a sample could lose its sign or be millions of ulps off ([#353](https://github.com/Rawframe-Project/maul-tween/pull/353)). Clip players that share no samples update about 8% faster in a context that makes event records, with every result the same bits ([#359](https://github.com/Rawframe-Project/maul-tween/pull/359)). The API and the ABI are unchanged.

### Changed

- Values change for these hosts only; every other result is the same bits: a host sampling a `linear()` easing, whether in a keyframe, a transition or a clip, a rough easing (`linear()` through its points) or a `mtwnFitLinearEasing` result, sees each sample whose step-by-step rounding was not already the correctly rounded value move by an ulp or more, and by far more where the line crosses 0. A clip timeline eased by `linear()` moves its children's times with it, so their event records' times, and a count where a crossing sat within that rounding of a sweep's end, may move too. Hosts that replay or compare frames across versions see these bits move ([#353](https://github.com/Rawframe-Project/maul-tween/pull/353)).
- In a context that makes event records, a clip player whose time no other player of its clip shares takes each timeline's times from its sweep of events instead of working them out again, and the timing computes its floors inline: 1,000 players of the bench's clip spread 1 ms apart update in 0.214 ms where they took 0.233 ms, and those in step as before ([#359](https://github.com/Rawframe-Project/maul-tween/pull/359)).

### Fixed

- A `linear()` sample carries each difference and the product with its exact error and rounds once ([#353](https://github.com/Rawframe-Project/maul-tween/pull/353)). It rounded six times, and where the product nearly cancelled the segment's start the product's rounding stood against a far smaller result: `linear(-0.3, 0.7)` at 0.3 gave 0 for -1.6653345369377347e-17, and `linear(-0.3, 0.5)` at 0.375 gave 2^-54 for 2^-57. Away from 0 the error was up to 2 ulps.

## [1.1.2](https://github.com/Rawframe-Project/maul-tween/compare/v1.1.1...v1.1.2) (2026-11-29)

This release makes `mtwnComputeTiming` follow Web Animations Level 1 in the one corner where it departed from it, which Chromium also follows ([#343](https://github.com/Rawframe-Project/maul-tween/pull/343)): the before phase of a node whose negative delay cuts its active interval short. Values and event records change there only. The API and the ABI are unchanged.

### Changed

- Values change for these hosts only; every other result is the same bits: a host with a node whose negative delay ends its active interval at or before 0 (the delay plus the active duration and the end delay at or below 0), filled backwards and sampled before 0, or at 0 going backwards. Its current iteration and its overall, simple, directed and transformed progress change there, and so do the values and velocities sampled from them and the iteration fields of its event records ([#343](https://github.com/Rawframe-Project/maul-tween/pull/343)).

### Fixed

- In the before phase of a negative delay that the end time cuts short, the overall progress and current iteration run past the last iteration, as Level 1 and Chromium have them ([#343](https://github.com/Rawframe-Project/maul-tween/pull/343)). Level 1 takes the active time there as the local time less the delay, which passes the active duration; the guard that keeps rounding from reaching an iteration past the last held it at the last iteration's end, though nothing rounds there. With a delay of -2 s, iteration start 2, 3 iterations of 0.5 s, fill both, alternate direction and steps(3, end), sampled at 0 going backwards, the current iteration was 5 and the progress 1; it is now 6 and 0, as in Chromium 153.

## [1.1.1](https://github.com/Rawframe-Project/maul-tween/compare/v1.1.0...v1.1.1) (2026-11-27)

This release corrects event records where they broke what the players guide and `mtwnEvent`'s header already promised. A crossing count is now the exact number of boundaries crossed however large a node's iteration start ([#329](https://github.com/Rawframe-Project/maul-tween/pull/329)) and however much a timeline reached before the sweep ([#335](https://github.com/Rawframe-Project/maul-tween/pull/335)). Past about 2^40 iterations it could be off, negative, or trap an assertion in Debug builds, and past 2^53 crossings within one iteration of a timeline it could be a few short. An iteration record names the iteration entered going forwards and the one left going backwards also where the boundary falls between two doubles ([#328](https://github.com/Rawframe-Project/maul-tween/pull/328)). A GCC 14 build in C23 now warns where a status is dropped, as other compilers did ([#320](https://github.com/Rawframe-Project/maul-tween/pull/320)). No value or velocity changes.

### Changed

- Event records change, each to what the documentation promised, for these hosts only; every other record is the same bits:
  - a host whose nodes start past about 2^40 iterations gets different crossing counts, now exact ([#329](https://github.com/Rawframe-Project/maul-tween/pull/329));
  - a host with a node whose iteration start is not 0, or a node nested in such a timeline, can see a crossing's clip and host time move by one double ([#329](https://github.com/Rawframe-Project/maul-tween/pull/329));
  - a host with more than 2^53 crossings of one point inside one iteration of a timeline gets different counts, now exact, and the first and last crossing times found from them may move with them ([#335](https://github.com/Rawframe-Project/maul-tween/pull/335));
  - a host whose iteration boundaries fall between two doubles sees a backward iteration record's `firstIteration` and a forward one's `lastIteration` change ([#328](https://github.com/Rawframe-Project/maul-tween/pull/328)).
- The players guide says a record's count is exact whatever the iteration start, and that the iterations a record names are what `mtwnComputeTiming` reports, the nearest double past 2^53 ([#329](https://github.com/Rawframe-Project/maul-tween/pull/329)).

### Fixed

- Crossing counts are exact however large a node's iteration start ([#329](https://github.com/Rawframe-Project/maul-tween/pull/329)). They were taken from the iteration as the timing model rounds it, at the magnitude of the start, so past 2^52 iterations a position moved by up to half an iteration. Counts changed where the rounded index changed rather than at a boundary, a closed sweep of one time could count a start, a backward sweep at a negative rate could skip one, and a count could fall below 0: it trapped `MTWN_ASSERT` in Debug builds and was reported negative in Release.
  - With 4 iterations of 1 s from iteration start 2^54, the count read 4 from t = 2.25 s, where exactly 2 iterations had started there and 3 by the end.
  - With 1 s iterations from iteration start 2, a sweep to 1 - 2^-53 s reached iteration 3's start, which is now reached in the next sweep: the old position rounded the boundary onto a different double than the exact one.
- Crossing counts stay exact where what a timeline reaches from its own start passes 2^53 within a sweep ([#335](https://github.com/Rawframe-Project/maul-tween/pull/335)). Such a sweep could count a few crossings too few even when its count was small and every time exact: under a 1 s iteration, an endless repeat of 2^-30 s whose every repeat crosses a mark 2^28 times reaches about 2^58 crossings, and a sweep of 2^-27 s across it counted 4 or 8 too few.
- An iteration record names the right iteration where its boundary falls between two doubles ([#328](https://github.com/Rawframe-Project/maul-tween/pull/328)). Going backwards, `firstIteration` named the iteration entered instead of the one left; going forwards, `lastIteration` named the iteration before the one entered last. On a track of 0.1 s iterations swept back from 0.38 s to 0.25 s, over the start of iteration 3 at 3 * 0.1 s, the record named 2 where it now names 3. Under a parent's reversed iteration the same held. No record's time or count moves, and mark records are unchanged.
- `MTWN_NODISCARD` is the `[[nodiscard]]` attribute under GCC 14 in C23 too ([#320](https://github.com/Rawframe-Project/maul-tween/pull/320)). GCC 14 reports C23 as `202000L`, below the `202311L` the macro required, so it expanded to nothing and a host built as C23 with GCC got no warning for a dropped status.

## [1.1.0](https://github.com/Rawframe-Project/maul-tween/compare/v1.0.0...v1.1.0) (2026-11-04)

This release makes `mtwnCreateClipPlayer` check its bindings in time linear in their count, where it compared each binding with every one before it ([#292](https://github.com/Rawframe-Project/maul-tween/pull/292)). A player of 2^20 bindings took 194 s to make at -O2 and now takes 12 ms. At the old rate, the 2^24 slots a clip may have would have taken about 11 hours. Two refusals of a def that binds a slot twice change their status, as below. `MTWN_ABI_VERSION` and a shared library's SOVERSION are now 1.1. A context def stamped by 1.0.0's headers is refused with `mtwn_errorVersion`, so a program built against 1.0.0 is rebuilt; its source builds unchanged. No value, velocity or event record changes.

### Changed

- `mtwnCreateClipPlayer` checks its refusals in this order, which its header now states: an invalid def, then the rate's limit, then the context's capacities of players and of bindings, and a slot bound twice last ([#292](https://github.com/Rawframe-Project/maul-tween/pull/292)). A def that binds a slot twice changes its status only where another refusal also applies:
  - with the context's players or bindings full, `mtwn_errorCapacity`, not counted as misuse, where it was `mtwn_errorInvalid`, counted;
  - with a rate past `MTWN_RATE_LIMIT`, `mtwn_errorLimit`, where it was `mtwn_errorInvalid`; both are counted as misuse.
- The clips guide and `mtwnClipTrack`'s header say that a track read with `mtwnClip_GetTrack` points into the clip's storage. The values layer takes it as it takes a track the host made, reading only within the counts the track states, so the host keeps it as it was read ([#299](https://github.com/Rawframe-Project/maul-tween/pull/299)).

## [1.0.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.17.0...v1.0.0) (2026-11-03)

This is the first release of 1. Maul Tween's API is settled, and from here it ships only minor and patch releases of 1 ([#273](https://github.com/Rawframe-Project/maul-tween/pull/273)). Every function, type, enum value, macro and struct field in `include/maul-tween/` keeps its name, signature and meaning across 1.y. The binary interface holds within a minor version. The API is the same as 0.17.0's, so a program built against 0.17.0 needs only a rebuild. `MTWN_ABI_VERSION` and a shared library's SOVERSION are now 1.0, and a context def stamped by 0.17.0's headers is refused with `mtwn_errorVersion`. No value, velocity or event record changes.

### Changed

- The getting started guide's Compatibility section states the promise 1.y keeps ([#273](https://github.com/Rawframe-Project/maul-tween/pull/273)):
  - what it covers, and the fields of the structs a maker fills, which it leaves out;
  - the binary interface within a minor version, with `MTWN_ABI_VERSION` and the SOVERSION at major.minor, and the CMake package taking any later 1.y;
  - a changelog line for any change of results;
  - no stored format to keep.
- The easing guide and `mtwnMakeElasticEasing`'s header give the largest difference from GSAP's and tween.js's elastic for every amplitude ([#272](https://github.com/Rawframe-Project/maul-tween/pull/272)). The new bound is `q (1 + q) 2^-10 / (1 - q 2^-10)`, with `q` the larger of the amplitude and 1. The old bound, `a (1 + a) 2^-10`, was too small below amplitude 1 and at large amplitudes. The curves do not change; `test_rival_easing` checks 90 of the rivals' curves against the new bound.

## [0.17.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.16.0...v0.17.0) (2026-11-03)

This release changes two results to follow the references they name, ahead of 1.0.0. A finished player given a new rate runs at it from the time it holds, so a positive rate keeps it finished at its end where it jumped back ([#264](https://github.com/Rawframe-Project/maul-tween/pull/264)). A path's direction through a hold or a step is the way the path goes on, as SVG 2's path directionality takes it, where it was the way it came ([#266](https://github.com/Rawframe-Project/maul-tween/pull/266)). The clips guide's GSAP porting notes now cover grids with fewer items than columns and every way a clip's positions differ from GSAP's timeline, each checked against GSAP 3.15.0's outputs ([#260](https://github.com/Rawframe-Project/maul-tween/pull/260), [#262](https://github.com/Rawframe-Project/maul-tween/pull/262)). Results change for a finished player given a positive rate (its time, the values it writes and its records), and for the direction and angle a host asks of a timed path through a hold or a step.

### Changed

- **Breaking:** `mtwnClipPlayer_SetRate` on a finished player runs it at the new rate from the time it holds, its start time set again from it, `start = now - current / rate` ([#264](https://github.com/Rawframe-Project/maul-tween/pull/264)). A positive rate keeps the player finished there. It kept the start time it finished with, as Web Animations' setting of the playback rate leaves it, so the next update put it back at `(now - start) * rate`: a 2 s clip finished at 12 s and given 0.5 at 12.5 s jumped back to 1.3 s and finished again at 14 s.
  - A finish after the change is no longer taken back, and the event records change with it: no iteration or end is crossed again.
  - A negative rate plays the player back from there at once, as before. Every other state takes the rate as before, by Web Animations' seamless update of the playback rate.
  - The specification's own seamless procedure would instead keep a finished player at its end for as long as it stood finished before a negative rate moves it. `docs/internals/timing.md` names this, and a running player's pending rate, as the two places the players depart from the specification's text.
  - `tools/oracle/player_oracle.py` writes Level 1's player procedures again from the specification, with those two departures, and `test_player` matches its 300 scripts to the bit.
- **Breaking:** `mtwnComputePathDirection` and `mtwnComputePathAngle` give a timed hold (a segment of no length between keyframes at different offsets) and a step the direction of the nearest later segment with a length, at its start, as SVG 2 moves past a segment of no length ([#266](https://github.com/Rawframe-Project/maul-tween/pull/266)). They gave the nearest earlier one, at its end. A path right to (1, 0), held there from 0.4 to 0.6 and then up, faced along x through the hold, and now faces up from 0.4.
  - Only at the path's end, where no segment with a length follows, do they still take the earlier one. A plain corner, a path without holds or steps, and every path at constant speed give the same bits.
  - The header and the values guide say that a cusp's outgoing direction is the library's choice, since SVG 2 leaves it open, and that Chrome takes the incoming direction at every boundary, against SVG 2's text.
- The clips guide's porting note for staggers covers a grid with fewer items than columns ([#260](https://github.com/Rawframe-Project/maul-tween/pull/260)): GSAP lays it out as one row of its items and spreads `each` over `count - 1`. A grid of one row whose origin GSAP puts off that row has no translation, measured across both axes. `test_rival_stagger` checks 832 of GSAP's cases.
- The clips guide names every way a clip's positions differ from GSAP's timeline, each with the translation a port needs ([#262](https://github.com/Rawframe-Project/maul-tween/pull/262)). These are a child's delay, a start before 0, a callback, the end after an endless child, percentages and a label not yet added. For a child before 0, it says what plays at the clip's time 0. `test_rival_position` checks 400 of GSAP's timeline scripts.

## [0.16.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.15.4...v0.16.0) (2026-11-03)

This release changes two stagger results, found by comparing staggers with GSAP's `distribute`, which the clips guide names as their model. A negative spacing now runs from the farthest items, as GSAP's does, so no offset falls below the start and every offset is a delay a transition takes ([#257](https://github.com/Rawframe-Project/maul-tween/pull/257)). An offset whose host easing turns out not finite when it is written is refused, where it was returned ([#254](https://github.com/Rawframe-Project/maul-tween/pull/254)). The guide's porting note now gives every translation a port from GSAP needs, checked against GSAP 3.15.0's own outputs ([#258](https://github.com/Rawframe-Project/maul-tween/pull/258)). Offsets change for every stagger with a negative spacing; no other value, velocity or event record changes.

### Changed

- **Breaking:** `mtwnComputeStagger` with a negative spacing puts the farthest items at the start and the nearest at the start plus the spread's size, on the easing turned around: an offset is `start - span * ease(1 - t)` ([#257](https://github.com/Rawframe-Project/maul-tween/pull/257)). It put the nearest items at the start and the others below it, on the same easing. A row of six from the first with a spacing of -0.1 gave 0, -0.1, ..., -0.5, which as delays a transition refuses; it now gives 0.5, 0.4, ..., 0, as GSAP does.
  - A linear stagger's offsets are the old ones moved up by the whole spread, each item keeping its place in the order. An eased one's follow the easing turned around, so they are not a shift of the old ones.
  - A negative amount over items all at one distance, a single item among them, gives every item `start - spacing`, where it gave `start`.
  - A stagger with a positive spacing or a spread of 0 gives the same bits.
- **Breaking:** `mtwnComputeStagger` refuses with `mtwn_errorInvalid` a stagger whose host easing gives a value that is not finite when an offset is written, where it returned `mtwn_success` with that offset not finite ([#254](https://github.com/Rawframe-Project/maul-tween/pull/254)). The easing is sampled at every item before any offset is written, so only a host function that gives another value at the same progress when sampled again gets there. Its offsets are then unspecified; every other refusal still writes none. Every offset of a success is finite, as the header says.
- The clips guide's "Porting from GSAP" note names every way a stagger differs from GSAP 3.15.0's `distribute`, each with its translation ([#258](https://github.com/Rawframe-Project/maul-tween/pull/258)):
  - GSAP's `each` becomes an amount;
  - its ratio points, and `"end"` and `"center"` in a grid, become points of the grid;
  - its `"edges"` becomes the center with the spacing negated;
  - GSAP rounds each offset to 1e-7.

  `tools/oracle/rivals.mjs` writes 448 of GSAP's cases, and `test/test_rival_stagger.c` checks that each case, translated as the note says, agrees within GSAP's rounding.

## [0.15.4](https://github.com/Rawframe-Project/maul-tween/compare/v0.15.3...v0.15.4) (2026-11-02)

This release keeps `linear()` easings monotonic where `mtwnIsEasingMonotonic` says they are, which a timeline's crossing count relies on ([#243](https://github.com/Rawframe-Project/maul-tween/pull/243)). A sample inside a segment could land an ulp past the segment's later point and step down at it. A sample moves only there, by at most about an ulp, so only hosts sampling `linear()` just below a point see it.

### Fixed

- A `linear()` sample no longer passes its segment's later point ([#243](https://github.com/Rawframe-Project/maul-tween/pull/243)). A segment's sample is `a + share * (b - a)`, and the rounded difference could carry it an ulp past `b` where the share is 1 or rounds to it: `linear(0, 0.03 1%, 0.3 3%, 1)` gave 0.30000000000000004 just below 3% and 0.3 at 3%. A timeline eased by such a curve could count a mark twice, depending on where the frames fell. Inside a segment the sample is now held at the point's output where it would pass it.
  - `mtwnSampleEasing`, and the tracks, transitions and timelines eased by `linear()`, its fits and rough easings included, change only at those progresses, just below a point, by at most about an ulp of the segment's larger output.
  - A clip's records change only where a timeline eased by such a `linear()` had a frame land there: a mark it crossed twice is now crossed once.

## [0.15.3](https://github.com/Rawframe-Project/maul-tween/compare/v0.15.2...v0.15.3) (2026-11-02)

This release fixes two ways the event records broke their promise that every crossing between two updates is counted, however far time moved. An endless node whose iteration passes the largest double is held there, as the timing model holds it, where its crossing count was NaN ([#237](https://github.com/Rawframe-Project/maul-tween/pull/237)). A sweep's count is taken between its two ends, so it no longer depends on how much the clip crossed before the sweep ([#241](https://github.com/Rawframe-Project/maul-tween/pull/241)). No value or velocity changes; event records change only for clips that cross more than 2^53 points before a sweep, or whose endless nodes pass the doubles. Each fix below names who sees it.

### Changed

- The players guide says a count of 2^64 or more is `UINT64_MAX`, and that an endless node whose iteration passes the largest double crosses nothing between two times past it. The `iteration` field of `mtwnTimingResult` says where it is infinite and what holds there.

### Fixed

- An endless node whose iteration passes the largest double no longer makes its crossing count NaN ([#237](https://github.com/Rawframe-Project/maul-tween/pull/237)). A track of 1e-308 s passes it after about 1.8 s, and one at an offset of -1e300 with a delay of -DBL_MAX at once. Release builds dropped such crossings without a word, and builds with assertions trapped in the update.
  - Between two times past the doubles the node is held at the end of its infinite iteration, as its values are, and nothing is crossed: no record changes there in Release.
  - In the frame in which an endless timeline passes the doubles, the marks below it now record `UINT64_MAX` crossings each way they run, where none were recorded.
- A sweep's records no longer depend on how much its clip crossed before the sweep began ([#241](https://github.com/Rawframe-Project/maul-tween/pull/241)). A count was the difference between what each end reached from the clip's start, and past 2^53, the doubles' last exact integer, that difference lost its low bits. A timeline of 1000 iterations of 1 s holding an endless track of 1e-18 s, swept by two doubles near 500 s, recorded 65,536 iterations where about 113,687 are crossed, and a record's first and last iterations landed where the rounded counts flipped, its last before its first.
  - A host sees corrected counts and first and last iterations only where a clip's nodes cross more than 2^53 points before a sweep, which takes iterations far below a microsecond in long or nested timelines. Where every count stays below 2^53 the records are the same bits.
  - A count through timelines nested to `MTWN_MAX_CLIP_DEPTH` stays linear in the depth.

## [0.15.2](https://github.com/Rawframe-Project/maul-tween/compare/v0.15.1...v0.15.2) (2026-11-02)

This release fixes two results that broke what the headers promise. An Oklab or OkLCh color far past its ends keeps each channel's sign ([#227](https://github.com/Rawframe-Project/maul-tween/pull/227)), and `mtwnIsEasingMonotonic` no longer approves a linear() easing whose halves step down where in-out or out-in joins them, so a timeline refuses it ([#230](https://github.com/Rawframe-Project/maul-tween/pull/230)). Values change only for colors driven past about 5.6e102 in Oklab or OkLCh; nothing within range moves. Each fix below names who sees it.

### Changed

- The easing and values guides say when linear() is monotonic in in-out and out-in, and that a color channel past the floats' range is held at the largest finite float of its sign in every space.

### Fixed

- An Oklab or OkLCh color whose coordinates pass about 5.6e102 has each channel at the largest finite float of its own sign, as the headers promise, in `mtwnMixColor`, color transitions, color tracks and `mtwnConvertColorFromSpace` ([#227](https://github.com/Rawframe-Project/maul-tween/pull/227)). A channel whose sum met infinities of both signs was held at `+FLT_MAX`: black to white at a progress of -1e110 gave `+FLT_MAX` in each channel, brighter than white, where sRGB gives `-FLT_MAX`. Oklab is the default space of transitions and tracks.
  - A host that drives a color that far, with a back overshoot past about 1e100 or a linear() output past the doubles' range for example, sees the corrected sign.
  - An OkLCh color so far out that its hue passes the doubles (a progress past about 1e307) takes a hue of 0, as a missing hue does, where its channels were held at `+FLT_MAX`.
  - Nothing within range moves: 800,000 mixes and conversions in every space and hue method give the same bits as 0.15.1.
- `mtwnIsEasingMonotonic` returns false for linear() in in-out ending above 1, or in out-in starting below 0, where it returned true ([#230](https://github.com/Rawframe-Project/maul-tween/pull/230)). Those modes join the curve's halves at 1/2, and such an easing steps down there: `linear(0, 2)` in in-out gives 1 just below 1/2 and 0 at it. `mtwnClip_AddTimeline` took a timeline eased so, and its marks could be counted twice, or trap in a build with assertions.
  - `mtwnClip_AddTimeline` now refuses such a timeline with `mtwn_errorInvalid`. A host that eased a timeline so sees the refusal.
  - Every other easing keeps its verdict, and no value, velocity or event record of an accepted clip changes.

## [0.15.1](https://github.com/Rawframe-Project/maul-tween/compare/v0.15.0...v0.15.1) (2026-11-01)

This release fixes five results that broke what the headers promise. A timeline eased by a cubic bezier or circ never steps back, so a mark at its end is crossed once ([#214](https://github.com/Rawframe-Project/maul-tween/pull/214)). A spring's settling time leaves room for the sample's rounding ([#216](https://github.com/Rawframe-Project/maul-tween/pull/216)). A stagger whose offsets would pass the doubles is refused ([#221](https://github.com/Rawframe-Project/maul-tween/pull/221)), an easing table holds a sample past the floats at the largest float ([#223](https://github.com/Rawframe-Project/maul-tween/pull/223)), and a host easing's NaN is taken as its progress and counted as misuse, while its infinity keeps equal ends in place ([#225](https://github.com/Rawframe-Project/maul-tween/pull/225)). Values change: circ samples everywhere, the child times of a timeline eased by a cubic bezier, the ends of spring transitions, and what a host easing's NaN or infinity gives. Each fix below names who sees it.

### Fixed

- A timeline's easing never decreases, as `mtwnIsEasingMonotonic` promises for circ in every mode and for a cubic bezier with both `y` in `[0, 1]`, CSS's `ease`, `ease-in`, `ease-out` and `ease-in-out` among them. Their samples could step back between two progresses a hair apart: circ by an ulp, a cubic bezier by an ulp next to its end (`ease`) up to 2.6e-5 (`cubic-bezier(1, 0, 0, 1)` near 1/2). A mark at the end of a timeline eased by `ease` could then be crossed twice, and a build with assertions trapped ([#214](https://github.com/Rawframe-Project/maul-tween/pull/214)).
  - Circ's samples move by at most 2^-53 wherever circ is sampled: `mtwnSampleEasing`, keyframes, transitions, timelines and the fit. Over a million progresses, 10% (in), 16% (out), 6% (in-out) and 9% (out-in) of them move. A host that plays circ and compares frames across versions sees these.
  - A timeline eased by a cubic bezier moves its children's times: within 2.3e-14 for CSS's keywords, and by up to 3.6e-6 near a vertical tangent, where the new value is the closer one. Event counts change only where they were wrong. A cubic bezier anywhere else (`mtwnSampleEasing`, keyframes, transitions) keeps its bits, so a timeline's values can differ from them by a few 1e-14 for CSS's keywords, as the easing and clips guides now say.
  - Such a timeline costs more to sample. 1,000 clip players each at its own time, their timeline eased by `ease`, take about 1.9 times as long to update as on 0.15.0; players in step share the sample and take 1.4% longer. A linear timeline takes 0.5% longer.
- `mtwnComputeSpringSettlingTime` gives a time from which `mtwnSampleSpring`'s offset and velocity stay within their tolerances, as it promised. The sample, rounded, could be just outside at that time: a 2 Hz critically damped spring from 0.1 at rest, both tolerances 1e-3, sampled a velocity 3 ulps past it ([#216](https://github.com/Rawframe-Project/maul-tween/pull/216)).
  - Every finite settling time moves later or stays: for tolerances from 1e-9 to 1, later by 1.1e-14 to 3.1e-11 relatively, and for tolerances near the subnormals by up to 2.1%. Spring transitions, and an inertia's hand-off to a spring, end later by as much. A host that compares a spring transition's end or its frames past it across versions sees it.
  - A start within both tolerances still settles at once, unless it is within the sample's rounding of a tolerance's edge, relatively about 1e-14 and up to about 4e-9 just above critical damping: then its time is just past 0 (a critical 2 Hz spring from 1e-3 at rest, to 1e-3: 2.77e-8 s).
  - The header and the physics guide say when the time is infinite: an undamped spring, or one decaying at a rate below about 4e-306, that does not start within both.
- `mtwnComputeStagger` refuses with `mtwn_errorInvalid`, writing nothing, a stagger whose offsets would pass the largest double, where it wrote infinity and returned `mtwn_success`: a start of 1e308 with an amount of 1e308 over 3 items, or an easing overshooting far past its ends. Every stagger accepted before with finite offsets gives the same bits ([#221](https://github.com/Rawframe-Project/maul-tween/pull/221)).
- `mtwnSampleEasingTable` holds a sample past the floats' range at the largest finite float of its sign, as every other float the library writes is held, where it wrote infinity: `cubic-bezier(0.5, 1e200, 0.5, 1)`, a back easing with an overshoot of 1e100 and `linear(0, -1e300)`, for example. A sample within the range keeps its bits ([#223](https://github.com/Rawframe-Project/maul-tween/pull/223)).
- A host easing's NaN is taken as the progress the function was called with, wherever it is sampled ([#225](https://github.com/Rawframe-Project/maul-tween/pull/225)). The same NaN gave a target `FLT_MAX`, a scale target a NaN velocity, a clip track the base where it came from the track's timing easing, and `mtwnSampleEasing` and the table NaN.
  - A context counts one misuse for each sample of an update that met one: a transition's value, and a clip track's value for each player. The count is the same with the sharing on or off, serially or on tasks. Calls without a context substitute without counting, so a fit or a rough easing whose host function gave NaN now succeeds where it was refused.
  - A host easing's infinity between equal ends keeps them, velocity 0, in every kind, as a transition and as a track. They showed `FLT_MAX` or NaN, and a scale track's cubic segment gave NaN between other keyframes too. `mtwnMixRotation` between equal ends far out (a progress of 1e20) gives the rotation, where it gave a zero quaternion.
  - A host whose easing returns NaN or infinity sees these values and the misuse count. An easing that never does gives the same bits.

## [0.15.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.14.0...v0.15.0) (2026-10-31)

This release follows the Maul family's conventions of .github v0.0.40. The enumerations are `int32_t` and the rough easing's flags `uint32_t`, so every struct holding one changes its layout, and the dropped events counter is `mtwnContext_GetEventsDropped` ([#207](https://github.com/Rawframe-Project/maul-tween/pull/207)). `mtwnContext_GetMisuse` no longer counts two refusals that depend on the library's state ([#203](https://github.com/Rawframe-Project/maul-tween/pull/203)). An unknown color space, hue method, angle method or rotation path is refused whatever the target's or track's kind ([#210](https://github.com/Rawframe-Project/maul-tween/pull/210)), and five corrections make the headers and guides say what the code does. No value, velocity or event record changes.

### Changed

- **Breaking:** the 25 enumeration typedefs are `int32_t`, no longer `uint8_t`, and `mtwnRoughDef.flags` is the new `mtwnRoughFlags`, a `uint32_t` ([#207](https://github.com/Rawframe-Project/maul-tween/pull/207)). Their values do not change. The 25 are `mtwnValueKind`, `mtwnNodeKind`, `mtwnPositionKind`, `mtwnEventKind`, `mtwnPhase`, `mtwnFill`, `mtwnDirection`, `mtwnAlternateEasing`, `mtwnStaggerOrigin`, `mtwnStaggerAxis`, `mtwnStaggerSpacing`, `mtwnSegmentKind`, `mtwnTransitionKind`, `mtwnVelocitySource`, `mtwnColorSpace`, `mtwnHueMethod`, `mtwnAngleMethod`, `mtwnRotationPath`, `mtwnComposite`, `mtwnPlayState`, `mtwnEasingKind`, `mtwnStepPosition`, `mtwnCssKeyword`, `mtwnEaseMode` and `mtwnRoughTaper`.
  - Every struct holding one changes its layout on some data model: every def, `mtwnEvent`, `mtwnBinding`, `mtwnTiming` and `mtwnClipNodeInfo`. A program rebuilds against the new headers.
  - A negative kind, mode or choice, which the signed types allow, is refused with `mtwn_errorInvalid` as an unknown one is, in a call, a def or a made easing, color mix or track; a path's keyframe kind is read within its tables.
  - The default context def's clip storage is 240 KiB, no longer 224 KiB, still 16 default clips: a default clip takes 14,808 bytes, where it took 14,280. With a task system, a group's share per binding grows from 60 to 68 bytes, and the default def's groups from about 900 KB to about 940 KB.
- **Breaking:** `mtwnContext_GetDroppedEventCount` is renamed `mtwnContext_GetEventsDropped`, as the family names a counter of work lost ([#207](https://github.com/Rawframe-Project/maul-tween/pull/207)).
- **Breaking:** `mtwnContext_GetMisuse` no longer counts two refusals the library's state decides ([#203](https://github.com/Rawframe-Project/maul-tween/pull/203)):
  - a stale id of a player the context handed out, kept or not, given to `mtwnDestroyPlayer`, `mtwnClipPlayer_GetState` or any clip player control. It is still refused with `mtwn_errorStale`. A player id never handed out still counts: the null id, an index past the highest slot used, generation 0 and a generation its slot has not reached;
  - `mtwnDestroyClip` refused with `mtwn_errorBusy` while a player holds the clip.

  Stale target and clip ids still count. A host now reads no misuse for stopping or reading a player after it ended, naming a kept player after destroying it, or destroying a clip a player still holds: the count is smaller for the same calls, never larger. The transitions guide no longer asks for `mtwnPlayer_IsValid` before stopping a transition that may have ended.

### Fixed

- `mtwnStartTransition` refuses an unknown color space, hue method, angle method or rotation path with `mtwn_errorInvalid` and one misuse whatever the target's kind, and `mtwnContext_MeasureTransition` an unknown angle method or rotation path. `mtwnMakeTrack` and `mtwnClip_AddTrack` refuse an unknown color space, hue method or angle method whatever the track's kind, as they already did the rotation path, the add counting one misuse. A kind that does not read the choice took any value, though `mtwnStartTransition`'s header said every unknown choice is refused ([#210](https://github.com/Rawframe-Project/maul-tween/pull/210)).
- The headers and guides say what the code does. None of these changes the code.
  - `mtwn_errorStale` is an id that names no live object: one destroyed since it was handed out, one never handed out, or the null id. `base.h` and the getting started guide said only the first ([#189](https://github.com/Rawframe-Project/maul-tween/pull/189)).
  - `context.h`'s opening comment names the const readers refused while the host's code runs: `mtwnTarget_GetState` called back in, and four readers inside an update's groups ([#190](https://github.com/Rawframe-Project/maul-tween/pull/190)).
  - `mtwnClipPlayer_GetState`'s header lists only the codes it returns. It said "As mtwnClipPlayer_Play", whose list has `mtwn_errorState` ([#191](https://github.com/Rawframe-Project/maul-tween/pull/191)).
  - A player whose clip has more than 128 nodes plays on the calling thread only when other players play the same clip. The threads guide and `mtwnContext_GetSerialAdvanceCount`'s header said it did whenever other players ran ([#192](https://github.com/Rawframe-Project/maul-tween/pull/192)).
  - `MTWN_SEEK_LIMIT`'s comment derived a margin of 16 from a bound that gives 8. It now derives it from the tighter bound the same lines give ([#195](https://github.com/Rawframe-Project/maul-tween/pull/195)).

## [0.14.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.13.0...v0.14.0) (2026-10-30)

This release finishes the API review for 1.0. The readers take the context const and read it when host code calls back in ([#170](https://github.com/Rawframe-Project/maul-tween/pull/170)). The calls on a clip's player are named for it ([#178](https://github.com/Rawframe-Project/maul-tween/pull/178)) and the two counters that were not are named `Get...Count` ([#176](https://github.com/Rawframe-Project/maul-tween/pull/176)). The reduced motion switch returns nothing ([#174](https://github.com/Rawframe-Project/maul-tween/pull/174)), the host easing's callback is a function type ([#172](https://github.com/Rawframe-Project/maul-tween/pull/172)), and `mtwnMakeTrack` takes the keyframes it rewrites first ([#184](https://github.com/Rawframe-Project/maul-tween/pull/184)). Three getters no longer crash on a null context, and a refused rough easing leaves its points. The getting started guide says what 1.0 will keep. No value, velocity or event record changes.

### Changed

- **Breaking:** ten readers take a `const mtwnContext*` ([#170](https://github.com/Rawframe-Project/maul-tween/pull/170)): `mtwnClip_GetTrack`, `mtwnClip_GetNode`, `mtwnClip_FindLabel`, `mtwnClip_GetDuration`, `mtwnTarget_GetValue`, `mtwnTarget_GetState`, `mtwnPlayer_GetState` (now `mtwnClipPlayer_GetState`), `mtwnContext_ReadTargets`, `mtwnContext_GetClipBytes` and `mtwnContext_MeasureTransition`. C callers compile as before; a C++ pointer to one of them has a new type.
  - Called back in from the host's code the context runs (a host easing, the allocator, the task system's functions), all but `mtwnTarget_GetState` now read the context as the call in progress has left it, where they returned `mtwn_errorBusy`, and count no misuse.
  - `mtwnTarget_GetState` is still refused when called back in: a target's velocity may be computed when read, by sampling a host easing, which could otherwise call it again without end.
  - While an update's clip players run in groups on the host's task system, `mtwnTarget_GetValue`, `mtwnContext_ReadTargets`, `mtwnClipPlayer_GetState` and `mtwnContext_MeasureTransition` called from the host's code are refused with `mtwn_errorBusy`, one misuse counted, their outputs left as they were, since a group may be writing what they read.
  - `mtwnDestroyClip` and `mtwnDestroyContext` release a clip's id before the host's free gets its block, so a free that reads back the clip finds the id stale.
- **Breaking:** the calls that take only a clip's player are named for it ([#178](https://github.com/Rawframe-Project/maul-tween/pull/178)):

  | Before | Now |
  |---|---|
  | `mtwnPlayer_Play`, `_Pause`, `_Reverse`, `_Finish`, `_Cancel` | `mtwnClipPlayer_Play`, `_Pause`, `_Reverse`, `_Finish`, `_Cancel` |
  | `mtwnPlayer_Seek`, `_Sweep`, `_SeekProgress`, `_SeekLabel` | `mtwnClipPlayer_Seek`, `_Sweep`, `_SeekProgress`, `_SeekLabel` |
  | `mtwnPlayer_SetRate`, `_SetWeight`, `_GetState` | `mtwnClipPlayer_SetRate`, `_SetWeight`, `_GetState` |
  | `mtwnCreatePlayer` | `mtwnCreateClipPlayer` |
  | `mtwnPlayerDef` | `mtwnClipPlayerDef` |
  | `mtwnDefaultPlayerDef` | `mtwnDefaultClipPlayerDef` |
  | `MTWN_PLAYER_DEF_COOKIE` | `MTWN_CLIP_PLAYER_DEF_COOKIE` |
  | `mtwnPlayerState` | `mtwnClipPlayerState` |

  `mtwnPlayerId`, `mtwnDestroyPlayer` and `mtwnPlayer_IsValid`, which take a transition's player too, and `mtwnPlayState` keep their names. Parameters, values and the cookie's value are unchanged.
- **Breaking:** `mtwnContext_GetDroppedEvents` is `mtwnContext_GetDroppedEventCount` and `mtwnContext_GetSerialAdvances` is `mtwnContext_GetSerialAdvanceCount`, as the family names its counters. Their parameters and behavior are unchanged ([#176](https://github.com/Rawframe-Project/maul-tween/pull/176)).
- **Breaking:** `mtwnContext_EnableReducedMotion` returns `void`. A null context changes nothing, and a call back in changes nothing and counts one misuse, as their refusals did; read the state with `mtwnContext_IsReducedMotionEnabled` ([#174](https://github.com/Rawframe-Project/maul-tween/pull/174)).
- **Breaking:** `mtwnEaseFunction` is a function type, `double (void* context, double progress)`, as the task hooks' are: `mtwnMakeHostEasing` takes, and `mtwnEasing.function` holds, a `mtwnEaseFunction*`. Passing a function's name compiles as before; a variable of the old type is declared `mtwnEaseFunction*` ([#172](https://github.com/Rawframe-Project/maul-tween/pull/172)).
- **Breaking:** `mtwnMakeTrack` takes the keyframes and their count first and the def third: `mtwnMakeTrack(keyframes, count, def, lengthsOut, mixesOut, trackOut)`. It rewrites the keyframes in place for angles and for rotations on the shortest path, so they are the call's object, as the family's conventions order it. A call in the old order no longer compiles ([#184](https://github.com/Rawframe-Project/maul-tween/pull/184)).
- `docs/user/getting-started.md` has a Compatibility section, linked from the README: what 1.0.0 will keep across 1.y (every function, type, enum value, macro and struct field in the headers, things only added), what it leaves out (the fields of the made value structs a host never reads), the binary interface within a minor version, and results the same bits on every platform, any change of a bit stated here. The transitions guide says to ask `mtwnPlayer_IsValid` before stopping a transition that may have ended ([#180](https://github.com/Rawframe-Project/maul-tween/pull/180)).

### Fixed

- `mtwnContext_GetMisuse`, `mtwnContext_GetSerialAdvanceCount` and `mtwnContext_GetMemoryBytes` read 0 from a null context, where they crashed, as the other getters do ([#165](https://github.com/Rawframe-Project/maul-tween/pull/165)).
- A refused `mtwnMakeRoughEasing` leaves the caller's points as they were. A host shape giving a value that is not finite past the first inner points left part of a new set there; the shape is now sampled at every inner point before one is written ([#168](https://github.com/Rawframe-Project/maul-tween/pull/168)).
- `mtwnFitLinearEasing` says what a refused fit leaves in its points, which its header called unspecified: the fit's first points, at most the capacity, exactly as a larger buffer would start, and the rest as they were ([#182](https://github.com/Rawframe-Project/maul-tween/pull/182)).

## [0.13.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.12.0...v0.13.0) (2026-10-30)

This release settles what a refused call on a context leaves in its outputs, as the Maul family's conventions say. A refused update, event read or target read now clears its array as far as a success could write it, so a host that misses a status reads nothing stale ([#160](https://github.com/Rawframe-Project/maul-tween/pull/160)). A call refused as busy, because host code the library runs called the context back in, now writes none of its outputs, since the call in progress may have written them ([#161](https://github.com/Rawframe-Project/maul-tween/pull/161)). Only refusals change: no value, velocity or event record does.

### Changed

- **Breaking:** a refused `mtwnContext_Update`, `mtwnContext_ReadEvents` or `mtwnContext_ReadTargets` now clears its array as far as a success could write it, where it left it as it was ([#160](https://github.com/Rawframe-Project/maul-tween/pull/160)):
  - the update's report gets the null id in its first `changedCapacity` entries, up to the context's target capacity;
  - the events read get zero records in their first `capacity` entries, up to the context's event capacity;
  - the targets read get `count` zero values, without a context too.

  A null context leaves the update's report and the events, since how far a success could write them depends on the context. A host that reused an array across a refused call now finds the null id or zeros there, not the last call's entries, so it checks the status before it reads the array.
- **Breaking:** a call back in from the context's own host code (a host easing, the allocator, the task system's functions or tasks), refused with `mtwn_errorBusy`, now writes none of its outputs ([#160](https://github.com/Rawframe-Project/maul-tween/pull/160), [#161](https://github.com/Rawframe-Project/maul-tween/pull/161)):
  - `mtwnContext_Update` leaves its total, and `mtwnContext_ReadEvents` its count and dropped count, beside the arrays they already left, where it set them to 0;
  - `mtwnContext_GetClipBytes`, `mtwnClip_GetTrack`, `mtwnClip_GetNode`, `mtwnClip_FindLabel`, `mtwnClip_GetDuration`, `mtwnTarget_GetValue`, `mtwnTarget_GetState` and `mtwnPlayer_GetState` leave their output as it was, where they cleared it.

  The creations still give the null id: `mtwnCreateTarget`, `mtwnCreateClip`, `mtwnCreatePlayer`, `mtwnStartTransition` and the `mtwnClip_Add...` calls' node. Host code that calls the context back in now finds these outputs as it left them, not 0.

## [0.12.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.11.0...v0.12.0) (2026-10-29)

This release gives every public name the Maul family's shape ([#148](https://github.com/Rawframe-Project/maul-tween/pull/148)): a call on the context starts with `mtwnContext_`, every other function starts with its verb, a switch is an `Enable` and `Is...Enabled` pair, and a callback type ends in `Function`. Each rename keeps the function's parameters and behavior, so a caller only updates its calls. No value, velocity or event record changes.

### Changed

- **Breaking:** thirteen public names are renamed ([#148](https://github.com/Rawframe-Project/maul-tween/pull/148)):

  | Before | Now |
  |---|---|
  | `mtwnGetContextMisuse` | `mtwnContext_GetMisuse` |
  | `mtwnGrowContext` | `mtwnContext_Grow` |
  | `mtwnMeasureTransition` | `mtwnContext_MeasureTransition` |
  | `mtwnContext_SetReducedMotion` | `mtwnContext_EnableReducedMotion` |
  | `mtwnContext_IsReducedMotion` | `mtwnContext_IsReducedMotionEnabled` |
  | `mtwnResultName` | `mtwnGetResultName` |
  | `mtwnEase` | `mtwnSampleEasing` |
  | `mtwnEaseCubicBezier` | `mtwnSampleCubicBezierEasing` |
  | `mtwnBind` | `mtwnMakeBinding` |
  | `mtwnLinearEasing` | `mtwnMakeLinearEasing` |
  | `mtwnTaskFn` | `mtwnTaskFunction` |
  | `mtwnEnqueueTaskFn` | `mtwnEnqueueTaskFunction` |
  | `mtwnFinishTaskFn` | `mtwnFinishTaskFunction` |

  Before 0.11.0, `mtwnMakeLinearEasing` was the maker of CSS's `linear()` from points, which is `mtwnMakeLinearPointsEasing` since 0.11.0. A call written for that maker passes points, so it no longer compiles.
- The user guides and samples use the new names ([#148](https://github.com/Rawframe-Project/maul-tween/pull/148)).

## [0.11.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.10.0...v0.11.0) (2026-10-28)

This release settles names and signatures ahead of 1.0.0 ([#135](https://github.com/Rawframe-Project/maul-tween/issues/135)). Every rename keeps the function's parameters and behavior. A caller updates its calls, and no value, velocity or event record changes, except a player weight given as a double (below).

### Changed

- **Breaking:** an unknown angle method is refused with `mtwn_errorInvalid`, counted as misuse, wherever an angle reads one. That covers `mtwnStartTransition` and `mtwnMeasureTransition` for an angle target, and `mtwnMakeTrack` and `mtwnClip_AddTrack` for an angle track. They took it as `mtwn_angleRaw`. Every call still taken gives the same results ([#137](https://github.com/Rawframe-Project/maul-tween/pull/137)).
- **Breaking:** `mtwnMixAngle`, `mtwnMixInteger` and `mtwnMixDiscrete` return `mtwnResult` and give their value through a new last parameter: `angleOut`, `valueOut` and `valueOut`. Each refuses with `mtwn_errorInvalid` a null out and a progress that is not finite, as every other mix does. `mtwnMixAngle` also refuses an unknown method, which it took as raw, and an angle that is not finite. Every call still taken gives the same bits ([#140](https://github.com/Rawframe-Project/maul-tween/pull/140)).
- **Breaking:** `mtwnPlayerDef.weight` is a `float`, and `mtwnPlayer_SetWeight` takes a `float`, as `mtwnBinding.weight` is. The def's layout changes. Hosts that give a player a weight that is not a float's value (`0.3` rather than `0.3f`) see every target the player writes compose by the float nearest it. A weight a float holds keeps its bits ([#138](https://github.com/Rawframe-Project/maul-tween/pull/138)).
- **Breaking:** the context's operations carry its name: `mtwnUpdate`, `mtwnReadEvents`, `mtwnReadTargets` and `mtwnGetClipBytes` are `mtwnContext_Update`, `mtwnContext_ReadEvents`, `mtwnContext_ReadTargets` and `mtwnContext_GetClipBytes` ([#141](https://github.com/Rawframe-Project/maul-tween/pull/141)).
- **Breaking:** every easing maker is named for its kind: `mtwnMakeCubicBezier`, `mtwnMakeSteps` and `mtwnMakeLinearEasing` (CSS `linear()` from points) are `mtwnMakeCubicBezierEasing`, `mtwnMakeStepsEasing` and `mtwnMakeLinearPointsEasing`. `mtwnLinearEasing`, the identity, keeps its name ([#142](https://github.com/Rawframe-Project/maul-tween/pull/142)).
- **Breaking:** every free function starts with its verb ([#143](https://github.com/Rawframe-Project/maul-tween/pull/143)):
  - `mtwnSpringMotionAt` and `mtwnSpringSettlingTime` are `mtwnComputeSpringMotion` and `mtwnComputeSpringSettlingTime`;
  - `mtwnDecayStopTime`, `mtwnDecayCrossingTime` and `mtwnBoundedDecayStopTime` are `mtwnComputeDecayStopTime`, `mtwnComputeDecayCrossingTime` and `mtwnComputeBoundedDecayStopTime`;
  - `mtwnPathDirection`, `mtwnPathAngle` and `mtwnZoomLength` are `mtwnComputePathDirection`, `mtwnComputePathAngle` and `mtwnComputeZoomLength`;
  - `mtwnShakeNoise` is `mtwnSampleShakeNoise`;
  - `mtwnColorToSpace` and `mtwnColorFromSpace` are `mtwnConvertColorToSpace` and `mtwnConvertColorFromSpace`;
  - `mtwnRubberBand` and `mtwnRubberBandInverse` are `mtwnApplyRubberBand` and `mtwnInvertRubberBand`;
  - and `mtwnSampleEasing`, which fills a table, is `mtwnSampleEasingTable`.
- **Breaking:** `mtwn_staggerCentre` is `mtwn_staggerCenter`, with the same value, as the family spells it ([#144](https://github.com/Rawframe-Project/maul-tween/pull/144)).
- **Breaking:** a transition's kind is named as every other kind: `mtwnTransitionSpec` is `mtwnTransitionKind`, and `mtwnTransitionDef.spec` is `kind` ([#145](https://github.com/Rawframe-Project/maul-tween/pull/145)).
- **Breaking:** a clip is sealed, so finishing is a player's alone: `mtwnClip_Finish` is `mtwnClip_Seal`, with the same statuses. The docs call such a clip sealed ([#146](https://github.com/Rawframe-Project/maul-tween/pull/146)).
- The user guides use the new names throughout ([#141](https://github.com/Rawframe-Project/maul-tween/pull/141) to [#146](https://github.com/Rawframe-Project/maul-tween/pull/146)).

## [0.10.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.9.0...v0.10.0) (2026-10-28)

### Added

- `MTWN_MIN_RATE`, 2^-20, names the smallest size of a clip's player's rate other than 0, which was written only as `1 / MTWN_RATE_LIMIT`. It is the same value, so every call takes and refuses what it did ([#126](https://github.com/Rawframe-Project/maul-tween/pull/126)).

### Changed

- **Breaking:** the results take the values and meanings every Maul library shares. `mtwn_errorStale` is -3 (was -5), `mtwn_errorState` -6 (was -7), `mtwn_errorVersion` -7 (was -4), `mtwn_errorLimit` -9 (was -3) and `mtwn_errorBusy` -10 (was -6); `mtwn_errorInvalid` stays -1 and `mtwn_errorCapacity` -2. These refusals change status:
  - a full pool or a room the def set is `mtwn_errorCapacity`, where it was `mtwn_errorLimit`: targets, players, clips, bindings, clip storage, a clip's nodes, keyframes and `linear()` points, and a transition's points;
  - an argument past `MTWN_MAX_COUNT`, `MTWN_MAX_CLIP_STORAGE`, `MTWN_MIN_RATE`, `MTWN_RATE_LIMIT` or `MTWN_SEEK_LIMIT`, an infinite rate, seek time or share included, is `mtwn_errorLimit`, where it was `mtwn_errorInvalid`; a NaN stays `mtwn_errorInvalid`;
  - a call back in from the host's code the context runs (a host easing, the allocator, the task system) is `mtwn_errorBusy`, where it was `mtwn_errorState`;
  - a transition's player given to a clip's control or to `mtwnPlayer_GetState`, and `mtwnPlayer_SeekProgress` on an endless clip, are `mtwn_errorInvalid`, where they were `mtwn_errorState`;
  - a timeline deeper than `MTWN_MAX_CLIP_DEPTH` keeps `mtwn_errorLimit` and now counts one misuse, as every other refused argument does.

  A caller that switched on the old statuses handles the new ones at those calls; one that logs or stores the raw numbers reads them anew. No value, velocity or event record changes ([#124](https://github.com/Rawframe-Project/maul-tween/pull/124)).
- **Breaking:** a clip's player keeps every start time finite, so its time can no longer become infinite. `mtwnCreatePlayer` and `mtwnPlayer_SetRate` refuse a rate other than 0 below `MTWN_MIN_RATE` (2^-20) in size. `mtwnPlayer_Seek`, `mtwnPlayer_Sweep`, `mtwnPlayer_SeekProgress` and `mtwnPlayer_SeekLabel` refuse a time past the new `MTWN_SEEK_LIMIT` (2^1000) in size: the argument, the share times the duration, or a root label's start. `mtwnClip_AddTrack` and `mtwnClip_AddTimeline` refuse a node that would take its clip's finite end past it. Each is `mtwn_errorLimit`, counted as misuse. These calls used to be taken: a share of 1e308 finished the player at an infinite time, and a rate of 5e-324 jumped it to its end at the next update. Every call still taken gives the same results ([#119](https://github.com/Rawframe-Project/maul-tween/pull/119)).
- **Breaking:** the public structs have no reserved fields. The reserved member is gone from `mtwnContextDef`, `mtwnClipDef`, `mtwnClipTrackDef`, `mtwnClipTimelineDef`, `mtwnPlayerDef`, `mtwnPosition`, `mtwnBinding`, `mtwnTiming`, `mtwnStagger`, `mtwnEasing`, `mtwnSpring`, `mtwnKeyframe`, `mtwnPath`, `mtwnTrackDef`, `mtwnTrack`, `mtwnColorMix`, `mtwnClipNodeInfo`, `mtwnPlayerState`, `mtwnTimingResult`, `mtwnTargetState` and `mtwnEvent`, and no call refuses a struct for a reserved byte any longer. A host that set one, or listed it in a positional initializer, drops it. Layouts change: on x86-64 `mtwnClipDef` shrinks from 24 to 20 bytes and `mtwnContextDef` from 104 to 96, and on 32-bit x86 many shrink by 4 to 8 bytes, `mtwnEvent` from 64 to 60. A cleared output is still 0 in every byte, its padding included. No value, velocity or event record changes ([#122](https://github.com/Rawframe-Project/maul-tween/pull/122)).
- The getting-started guide lists every result with its value, and the players guide gives the bounds of a rate and of a seek ([#119](https://github.com/Rawframe-Project/maul-tween/pull/119), [#124](https://github.com/Rawframe-Project/maul-tween/pull/124)).

### Fixed

- `mtwnComputeTiming`, and a clip's timelines and tracks, no longer take the iteration and the overall progress to infinity where a repeat delay and an `iterationStart` of very long iterations take the position on the cycles past the doubles. Such a timing now gives what it gives without the overflow: iterations of 1e308 s from an `iterationStart` of 2.5, with a repeat delay, at rate 0.5 and local time 1.4 give iteration 2 and overall progress 2.5, as they do without the delay. A build with assertions no longer traps sweeping a clip over such a track. Two cases whose count no double can carry stay infinite: cycles whose count itself passes the doubles, and a start past 2^53 cycles whose count rounds by more than one. Results change only where they were infinite, or the iterations' end, before; a clip's directions, incremental steps and event iterations follow ([#117](https://github.com/Rawframe-Project/maul-tween/pull/117)).

## [0.9.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.8.0...v0.9.0) (2026-10-27)

### Changed

- **Breaking:** `mtwnComputeTiming(timing, localTime, backwards, resultOut)` returns `mtwnResult` (`MTWN_NODISCARD`) where it returned `void`. It refuses with `mtwn_errorInvalid`, leaving the result as it was, a null timing or result, a timing `mtwnValidateTiming` refuses (a playback rate of 0, nonzero padding, an easing of an unknown kind or with fields no maker gives), and a local time that is NaN or negative infinity. A caller takes the returned status; a refused call leaves the result as it was. Every call it still takes gives the same bits ([#87](https://github.com/Rawframe-Project/maul-tween/pull/87)).
- On WebAssembly the float environment's entries compile away, so each wrapper compiles to its worker alone: the web build's library is about 8 KB smaller, with the same results. Other targets are unchanged ([#108](https://github.com/Rawframe-Project/maul-tween/pull/108)).

### Fixed

- `mtwnComputeTiming`, and the clips' timelines and tracks that compute the same way, keep the iterations at their end where rounding lost them. An active duration that rounds to 0, or a repeat delay's cycle that swallows the active time, no longer leaves the overall progress at the start with the iteration before it. A start so large that adding the iterations rounds back to it no longer holds the iteration before the start's. A repeat delay no longer gives NaN where an effect is due. A clip's values, directions and event iterations follow ([#100](https://github.com/Rawframe-Project/maul-tween/pull/100)).
- `mtwnSpringSettlingTime` no longer returns a time before the motion settles when a product of the start with a coefficient underflows, for a spring with a subnormal `w0^2`, or when one bound's time is NaN. A start already settled on a spring of subnormal rate gets 0 where it got infinity. A spring transition that ends by it ends at the new time. Elsewhere a time moves only within rounding, where a tolerance lies at a bound's peak, and never early ([#90](https://github.com/Rawframe-Project/maul-tween/pull/90)).
- An undamped spring with an infinite offset tolerance no longer stops a build with assertions in `mtwnSpringSettlingTime`; every settling time keeps its bits ([#95](https://github.com/Rawframe-Project/maul-tween/pull/95)).
- `mtwnDecayCrossingTime`, `mtwnDecayStopTime` and `mtwnSampleDecay` stay within the doubles on the way to results that lie within them, where they used to give infinity, 0 or a value with few digits. Every input that worked before keeps its bits ([#92](https://github.com/Rawframe-Project/maul-tween/pull/92)).

## [0.8.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.7.0...v0.8.0) (2026-10-26)

### Changed

- **Breaking: punches, shakes and the rubber band check their
  arguments.** `mtwnSamplePunch`, `mtwnSampleShake` and
  `mtwnShakeNoise` return `mtwnResult` and give their factor through
  the new `factorOut`. Each refuses with `mtwn_errorInvalid` a null
  pointer, a punch or shake whose fields its maker would refuse, and a
  NaN time; an infinite time stays taken. A shake of 2^53 lattice
  points or more over its duration is refused, where a forged one of
  2^64 or more cast an index past `uint64_t`'s range, which was
  undefined behavior in every build. `mtwnRubberBand` and
  `mtwnRubberBandInverse` return `mtwnResult` and give their result
  through the new `offsetOut` and `dragOut`. They refuse with
  `mtwn_errorInvalid` a null out, a dimension or coefficient not above
  0, and a NaN drag or offset, exactly the inputs that gave 0 before.
  Every output is unchanged on refusal, and every input still taken
  gives the same bits. A call costs up to about 11 ns more
  ([#76](https://github.com/Rawframe-Project/maul-tween/pull/76)).
- **Breaking: color, rotation, scale and zoom mixes are checked where
  they are sampled.** `mtwnMixColor`, `mtwnMixRotation`,
  `mtwnMixScale` and `mtwnMixZoom` return `mtwnResult` and give their
  value through the new `colorOut`, `rotationOut`, `scaleOut` and
  `viewOut`; `mtwnZoomLength` returns `mtwnResult` and gives the length
  through `lengthOut`. Each refuses with `mtwn_errorInvalid` a null
  pointer and a mix whose fields are outside their ranges, and the
  samplers also refuse a progress that is not finite.
  `mtwnSampleTrack` refuses a segment whose color or rotation mix,
  where it reads one, fails that check. A mix that
  passes gives no undefined behavior and no NaN, but is not promised to
  equal what a maker would give: a color or rotation is finite, held
  within the floats, and a scale or zoom reaches infinity or 0 only
  past the doubles' range. Every output is unchanged on refusal. A
  rotation, here and wherever transitions, tracks and layers slerp, is
  held within the finite floats; a maker's rotation changes no bits
  except where a float would have been infinite. Results for a maker's
  mix are otherwise unchanged. A checked call costs about 4 to 17 ns
  more. Transitions, layers and clips pay nothing per sample beyond the
  rotation's hold; `mtwnSampleTrack` pays the check of the segment's
  mix it reads. This completes the mixes, punches and shakes part of
  [#60](https://github.com/Rawframe-Project/maul-tween/issues/60); its
  timing part is still to come
  ([#82](https://github.com/Rawframe-Project/maul-tween/pull/82)).

### Fixed

- `mtwnMixZoom` no longer gives a NaN centre for a maker's mix far
  outside progress 0 to 1. Past about 710 along the path the centre
  settles on its limit, as the header says the path extends, and the
  width is unchanged everywhere. Results change only where a field was
  NaN or infinite before; no finite field changes a bit. A sample
  costs up to about 3 ns more
  ([#81](https://github.com/Rawframe-Project/maul-tween/pull/81)).

## [0.7.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.6.0...v0.7.0) (2026-10-25)

### Changed

- **Breaking: paths and tracks are checked where they are sampled.**
  `mtwnSamplePath`, `mtwnPathDirection`, `mtwnPathAngle` and
  `mtwnSampleTrack` return `mtwnResult`, and every output is unchanged
  on refusal: `mtwnPathAngle` gives its angle through the new
  `angleOut`, and `mtwnSampleTrack` its value through the new
  `valueOut`. Each refuses with `mtwn_errorInvalid` a null struct or
  output, a progress that is not finite, a path or track whose fields
  no maker gives, and the segment it reads unless its kind is known (at
  constant speed, not a step) and, when its keyframes time it, its
  easing is a maker's. Keyframes or lengths the host changes after
  making give an unspecified value, but nothing is read outside their
  arrays; what a keyframe's easing references, such as `linear()`'s
  points and their count, stays the host's. At constant speed a
  keyframe changed to NaN no longer makes one sample cost about 600,000
  evaluations. A sample costs 1 to 13 ns more. Results for every input
  still taken are unchanged. This is the path and track part of
  [#60](https://github.com/Rawframe-Project/maul-tween/issues/60)
  ([#70](https://github.com/Rawframe-Project/maul-tween/pull/70)).
- **Breaking: a spring easing whose squared frequency is infinite is
  refused.** `mtwnMakeSpringEasing` refuses with `mtwn_errorInvalid` a
  spring whose natural frequency, in radians a second, times the
  duration reaches 2^512 (about 1.34e154); it used to make such an
  easing from a critical spring, which eased finite, and already
  refused an overdamped one. `mtwnEase` and every call taking an easing
  refuse a spring easing whose squared frequency is infinite, which a
  host-written one could have and which eased NaN. Every easing still
  made gives the same bits
  ([#73](https://github.com/Rawframe-Project/maul-tween/pull/73)).

## [0.6.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.5.0...v0.6.0) (2026-10-25)

### Changed

- **Breaking: `linear()` points are copied where an easing enters a
  context.** A transition, track or timeline eased by `linear()` copies
  the points into the context, so the host's array may change or go once
  the call returns. `mtwnContextDef` gains `pointsPerTransition` and
  `mtwnClipDef` gains `pointCapacity`, both 64 by default, which changes
  both defs' layout; a host with no `linear()` transitions may set
  `pointsPerTransition` to 0 and pay nothing. A transition with more
  points than `pointsPerTransition`, and a track or timeline whose
  points pass the clip's `pointCapacity`, are refused with
  `mtwn_errorLimit`. Points the host changed from their maker's
  canonical form (an input or output not finite, or an input below the
  one before) are refused with `mtwn_errorInvalid`. A refusal leaves the
  running transition as it was. `mtwnGrowContext` moves each running
  transition's points and refuses a smaller `pointsPerTransition`. The
  default context grows by 256 KiB, the default clip by 1 KiB, and the
  default clip storage from 208 KiB to 224 KiB. A start pays about 1 ns
  a point for the check and the copy; an update costs the same as
  before. With 0.5.0 this completes the easing part of
  [#60](https://github.com/Rawframe-Project/maul-tween/issues/60)
  ([#68](https://github.com/Rawframe-Project/maul-tween/pull/68)).
- **Breaking: every easing entering the library is checked.**
  `mtwnValidateTiming` (and so `mtwnComputeTiming`), `mtwnMakePath`,
  `mtwnMakeTrack`, the stagger functions and the clips refuse an easing
  no maker produced, as the easing calls already do. Results for every
  input still taken are unchanged
  ([#68](https://github.com/Rawframe-Project/maul-tween/pull/68)).
- On 32-bit x86 the library is built with SSE2 math
  (`-msse2 -mfpmath=sse`), so it needs a processor with SSE2, and every
  build now leaves trapping math at the compiler's default, from the
  family's compiler flags. The GCC builds, 64-bit and 32-bit x86, pass
  every suite unchanged, the determinism hash and the oracle tables
  included
  ([#67](https://github.com/Rawframe-Project/maul-tween/pull/67)).

## [0.5.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.4.0...v0.5.0) (2026-10-25)

### Changed

- **Breaking: easings are checked wherever a call takes one.**
  `mtwnEase`, `mtwnEaseCubicBezier` and `mtwnIsEasingMonotonic` return
  an `mtwnResult` and give their results through pointers, unchanged on
  refusal. They, `mtwnSetEaseMode`, `mtwnSampleEasing`,
  `mtwnFitLinearEasing`, `mtwnMakeRoughEasing` (its shape) and a
  transition's start and measure refuse an easing whose fields are not
  as its maker sets them. `mtwnEase` and `mtwnEaseCubicBezier` refuse a
  progress that is not finite, and `mtwnEaseCubicBezier` refuses an
  easing of another kind instead of returning NaN. Results for every
  input still taken are unchanged, but for the fixes below. A sample
  through `mtwnEase` costs about 2 to 12 ns more; a transition checks
  its easing once, at start.
  This is the second part of
  [#60](https://github.com/Rawframe-Project/maul-tween/issues/60)
  ([#64](https://github.com/Rawframe-Project/maul-tween/pull/64)).
- **Breaking: makers refuse easings that could not stay finite.**
  `mtwnMakeElasticEasing` refuses an amplitude past 512, and a period
  below 2^-10, after an amplitude below 1 has stretched it.
  `mtwnMakeCubicBezier` refuses a y past 2^1000 in magnitude.
  `mtwnMakeSpringEasing` refuses a spring that oscillates more than
  once in 2^-10 of the duration, and one whose eased progress could pass
  the doubles' range
  ([#64](https://github.com/Rawframe-Project/maul-tween/pull/64)).

### Fixed

- CSS curves are finite for every finite progress, in every mode. Where
  a cubic bezier's end tangent, a `linear()` extension or a step far
  past its end gave infinity or NaN, it now gives the largest finite
  double of its sign, or a flat tangent's end. `linear()` with inputs
  spanning more than the doubles interpolates instead of giving its
  first output. The free `linear()` sampler is finite for any finite
  points, so points the host changes after making the easing give an
  unspecified but finite value. Every result that was already finite
  keeps its bits
  ([#64](https://github.com/Rawframe-Project/maul-tween/pull/64)).

## [0.4.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.3.0...v0.4.0) (2026-10-25)

### Changed

- **Breaking: springs and decays are checked wherever a call takes
  one.** `mtwnSpringMotionAt`, `mtwnSampleSpring`,
  `mtwnSpringSettlingTime`, `mtwnSampleDecay`, `mtwnDecayStopTime`,
  `mtwnDecayCrossingTime`, `mtwnSampleBoundedDecay` and
  `mtwnBoundedDecayStopTime` return an `mtwnResult` and give their
  results through pointers, unchanged on refusal. They refuse a spring,
  decay or bounded decay no maker produced, a start that is not finite,
  a time below 0 or NaN, and a tolerance or stop speed not above 0,
  which used to give infinity. `mtwnMakeBoundedDecay` and
  `mtwnMakeSpringEasing` refuse a decay or spring no maker produced,
  and spring transitions and bounded decay transitions refuse a spring
  whose derived fields or regime differ from what its frequency and
  ratio make. Results for every input still taken are unchanged. A
  sample costs a few nanoseconds more (5 to 8 ns for a spring, 2 to
  4 ns for a decay, 15 to 21 ns for a bounded decay); a transition
  checks once, at start. This is the first part of
  [#60](https://github.com/Rawframe-Project/maul-tween/issues/60)
  ([#62](https://github.com/Rawframe-Project/maul-tween/pull/62)).

## [0.3.0](https://github.com/Rawframe-Project/maul-tween/compare/v0.2.1...v0.3.0) (2026-10-25)

### Changed

- **Breaking:** `mtwnValidateTiming` refuses timings whose active
  duration, end time or iteration cycle would overflow a double, and so
  do `mtwnClip_AddTrack` and `mtwnClip_AddTimeline`, which check a
  node's timing, with `mtwn_errorInvalid`. `timing.h` already promised
  that a negative rate needs a finite active duration, whose end a
  backward play starts from. 0.2.1 checked only iterations times
  duration, so it accepted backward timings whose repeat delays or small
  rate overflowed the active duration, and those gave NaN iterations.
  Newly refused: finite iterations and duration whose active duration
  overflows, played forwards, which became endless; an end time (delay
  plus active duration plus end delay) past a double, which became
  endless the same way; a duration plus repeat delay past a double,
  whose iterations came out NaN; and a child that would give a timeline
  lasting as long as its children such a timing, which leaves the clip
  as it was. Endless timings played forwards stay valid: infinite
  iterations or an infinite duration with a positive rate. Infinitely
  many iterations of nothing, or none of an infinite duration, last 0
  and are checked as finite ones are. Keep a timing's sums within a
  double; every timing within one validates and computes as before.
- Code is larger where `timing.h` links: values 60,185 bytes (from
  59,673), clips 151,836 (151,388), and the whole library 169,666
  (169,218), as `tools/code_size.py` measures them.

## [0.2.1](https://github.com/Rawframe-Project/maul-tween/compare/v0.2.0...v0.2.1) (2026-10-25)

### Fixed

- A target that a clip's track wrote at full weight and an eased
  transition of numbers then wrote over in the same update reported a
  wrong velocity, hundreds of times too large: the track's, worked out
  against the transition's value. `mtwnTarget_GetState`, a transition
  started on the target (such as a spring taking its velocity) and a
  clip layer composed over it now get the transition's velocity. The
  value was always right
  ([#50](https://github.com/Rawframe-Project/maul-tween/pull/50)).

## [0.2.0](https://github.com/Rawframe-Project/maul-tween/releases/tag/v0.2.0) (2026-10-24)

### Changed

- **Breaking:** a spring whose start overflows its settling bound now
  gets its true settling time, where 0.1.0 gave infinity. This covers a
  coefficient that overflows, two products that overflow with opposite
  signs, and, for a slow spring, a bound that overflows on the way.
  `mtwnSpringSettlingTime` and `mtwnBoundedDecayStopTime` return the
  true, finite time. A spring transition from such a start, or a
  bounded decay handing over to a spring, ends at that time: the end
  value becomes the target's base and an end record is written, where
  before it ran until replaced or stopped. An absurdly stiff spring from
  far out really settles almost at once. Every result that did not
  overflow keeps its bits.
- Code is larger by 320 to 384 bytes a part: curves 27,545 bytes (from
  27,161), values 59,673 (59,289), transitions 62,937 (62,617), clips
  151,388 (151,004), and the whole library 169,218 (168,834), as
  `tools/code_size.py` measures them. An ordinary `mtwnSpringSettlingTime`
  takes 3,204 instructions where it took 3,169.
- The user guide's clips, transitions and players pages open with a
  list of their sections.

## [0.1.1](https://github.com/Rawframe-Project/maul-tween/releases/tag/v0.1.1) (2026-10-24)

### Changed

- The context calls the host's allocator in the host's own
  floating-point environment, not the library's.
- Every public call that computes switches to the library's
  floating-point environment and back, about 45 instructions:
  `mtwnEaseCubicBezier` takes 315 instructions where it took 272,
  `mtwnSampleSpring` 474 where it took 399, and an empty `mtwnUpdate`
  188 where it took 166.
- Code is larger. A program links 0.8 to 4.7 kB more, by the parts it
  uses: curves 27,161 bytes (from 26,345), values 59,289 (57,945),
  transitions 62,617 (61,465), clips 151,004 (147,420), and the whole
  library 168,834 (164,098), as `tools/code_size.py` measures them.
  The wrappers add about 70 bytes each; building with
  `-fno-math-errno` takes back about 0.3 to 1.2 kB of that per part.

### Fixed

- Calls outside the update and the clips' and transitions' work ran in
  the host thread's floating-point environment. The easings, springs,
  decays, interpolation, paths, timing, samplers and fits did, and so
  did several context calls. A host thread with flush-to-zero,
  denormals-are-zero or a rounding mode other than nearest got other
  bits from them than other hosts do. Every public call that computes
  now runs in the library's environment, so those threads get the
  default environment's bits. Hosts in the default environment see no
  change.
- On 32-bit x86, glibc's `sqrt` and `ldexp` compute on the x87
  unit, which rounded by the host's x87 setting: under upward rounding,
  `mtwnMakeZoomMix` gave other bits. The library's environment there
  now also sets the x87 control word (round to nearest, every exception
  masked, 64-bit precision), and the library is built with
  `-fno-math-errno`, so `sqrt` is always the SSE instruction.

## [0.1.0](https://github.com/Rawframe-Project/maul-tween/releases/tag/v0.1.0) (2026-10-24)

### Added

- `mtwnEaseCubicBezier` samples a cubic-bezier easing with the same
  bits as `mtwnEase`. With link-time optimization or unused sections
  dropped, a program that samples cubic beziers only through it links
  none of the other curves.

### Changed

- An underdamped spring whose phase (damped rate times time) is at
  least 2^52 radians while its envelope is not yet 0 now takes its sine
  from the exact argument reduction. There, `mtwnSpringMotionAt`,
  `mtwnSampleSpring` and the spring easings, bounded decays and spring
  transitions built on them return different bits; results below 2^52
  are unchanged.
- Grouped players cost less: with groups, an update of 1,000 players in
  step takes 1.6% more instructions than without them, down from 14.4%.

### Fixed

- A critical or overdamped spring whose start overflows its settling
  bound (stiffness times offset past about 1.8e308) gave a NaN settling
  time. `mtwnSpringSettlingTime` and `mtwnBoundedDecayStopTime` now
  return infinity, as the capped path already did. A spring transition
  from such a start, which ended at once (a path jumped to its target,
  other kinds ended with the other channels), now never ends by
  settling. Where only the offset bound overflowed, the settling time
  was the velocity bound's early finite time; it is now infinity too.

## [0.0.1](https://github.com/Rawframe-Project/maul-tween/releases/tag/v0.0.1) (2026-10-24)

The first release: easing, springs, tweens and timelines driven by the
host's clock, with the same results on every platform.

### Added

- Easings: Penner's power, sine, expo, circ, back, elastic and bounce
  curves landing exactly on 0 and 1, CSS Easing Level 2's keywords,
  `cubic-bezier()`, `steps()` with every jump position and `linear()`
  with points, rough easings from a seed, springs as easings and host
  functions, each in the in, out, in-out and out-in modes, with even
  tables and `linear()` points fitted to a tolerance.
- Springs in closed form, made from stiffness and damping, a frequency
  and damping ratio, or a perceptual duration and bounce, with settling
  times; decay from a rate or iOS's deceleration, landing on a chosen
  end or held between bounds by a spring; iOS's rubber band; punch and
  seeded shake, with the shake's noise alone for trauma-driven shakes.
- Interpolation of numbers and vectors, colors in Oklab, OkLCh, linear
  sRGB or sRGB as CSS Color 4 interpolates them, angles with CSS's hue
  methods, rotations by slerp, integers, discrete values, scales in
  their logarithm, and van Wijk and Nuij's smooth zoom and pan.
- Keyframe paths and tracks of every value kind: linear, step, Bezier,
  centripetal Catmull-Rom and monotone segments, at constant speed if
  asked, with the path's direction and angle.
- Web Animations' timing with a playback rate per node, a repeat delay
  and a choice of how reverse iterations ease; staggers over a row or a
  grid from any origin.
- A context of targets in one block from the host's allocator, with
  fixed capacities, grown only when the host asks, and transitions by an
  easing, a spring or a decay that start from a target's current value
  and velocity, shortened on reversal as CSS Transitions does, with
  durations set from a measured distance.
- Clips of tracks on nested timelines with positions, labels and marks;
  players with Web Animations' play, pause, reverse, finish, cancel,
  seek and rate; layers composed by replace and add with weights;
  incremental tracks; events as counted records in a bounded queue.
- Reduced motion, under which what can finish finishes at once and
  what is marked essential plays on.
- Clips' players run on the host's task system with the same results
  as on one thread, and players of one clip in step share their work.
- Results that are the same bits on x86-64, 32-bit x86 with SSE2,
  AArch64 and WebAssembly, whatever the host's floating-point
  environment.
- A static or shared library, a CMake package and a pkg-config module;
  Linux, macOS, Windows with `clang-cl`, and WebAssembly.

### Changed

- Against the withdrawn 1.0 releases: sine and cosine are within 1 ulp
  for every finite argument, so results change where an argument
  reaches 1.5 * 2^20 radians, which were bounded but inexact before:
  an underdamped spring sampled that far into its oscillation, an
  elastic easing of a very short period, and an OkLCh color mix, a
  sine easing or a slerp extrapolated that far.
- Breaking against the withdrawn 1.0 releases: `mtwnGetClipBytes` now
  takes the context as its first argument; the transition, clip, clip
  track, clip timeline and player defs lose their `version` field, the
  transition def's value methods move after `target`, the player def's
  `bindingCount` before `bindings`, the clip track def's `keyframeCount`
  after `slot`, and the player, clip track and timeline defs' reserved
  bytes grow. Only the context def carries the ABI version, which holds
  the whole release before 1.0.
