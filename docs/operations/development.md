# Development

How to build, test and change Maul Tween as a maintainer. Building and installing as a user is in [getting-started.md](../user/getting-started.md); what the checks run and their time budgets is in [checks.md](checks.md), and how a release is made in [release.md](release.md).

## Contents

- [Toolchain](#toolchain)
- [Build options for development](#build-options-for-development)
- [Running one test](#running-one-test)
- [Generated files](#generated-files)
- [Code size](#code-size)
- [Benchmarks](#benchmarks)
- [Fuzzing](#fuzzing)
- [Debugging a failure](#debugging-a-failure)
- [Shared family files](#shared-family-files)

## Toolchain

- CMake 3.25 or newer and Ninja.
- GCC 14 and Clang 20 (`clang-20`, `clang-tidy-20`), with the sanitizer and libFuzzer runtimes (`libclang-rt-20-dev` on Debian and Ubuntu). GCC 13 is refused by `cmake/CompilerFlags.cmake`.
- `clang-format` at the version CI pins: `pip install clang-format==22.1.5`. Another version formats differently.
- Python 3 for the checks, the generators, the oracles and the documentation site (`pip install markdown==3.6` for the site only).
- For the rival oracle and the Chromium checks only: Node and npm for their fetch, and Docker for their runs. Emscripten for web builds.

## Build options for development

| Option | Effect |
|---|---|
| `MAUL_TWEEN_WERROR` | Warnings as errors, as CI builds. |
| `MAUL_TWEEN_SANITIZE` | AddressSanitizer and UBSan. |
| `MAUL_TWEEN_TSAN` | ThreadSanitizer. |
| `MAUL_TWEEN_COVERAGE` | gcov instrumentation. |
| `MAUL_TWEEN_FUZZ` | The libFuzzer targets, `fuzz_api`, `fuzz_values` and `fuzz_fit` (Clang only). |
| `MAUL_TWEEN_BUILD_TESTS`, `_BENCH`, `_SAMPLES` | On when the project is built on its own. |

`MTWN_ASSERT` is on in every build without `NDEBUG` (Debug, the sanitizer builds and the fuzz builds) and traps with `__builtin_trap`, so a debugger or a core dump stops at the failing check.

## Running one test

Every suite is `test/test_<name>.c`, one executable and one CTest test named and labeled `<name>`:

```sh
cmake --preset linux-clang-20-asan
cmake --build --preset linux-clang-20-asan
ctest --preset linux-clang-20-asan -L player
./out/linux-clang-20-asan/test_player
```

The presets in `CMakePresets.json` are the CI cells, each built in `out/<preset>`; the test presets leave out the tests labeled `nightly`, except `linux-clang-20-nightly`, which runs them all. A suite with nightly scenes takes their name as its argument (`./out/linux-clang-20-asan/test_sweep twins`). A suite prints one line per failed check, with what broke and its file and line. White-box suites include `src/` and are not built in shared builds. The fuzz targets' seeds and a fixed set of random inputs run in CTest as `fuzz_api`, `fuzz_values` and `fuzz_fit`.

## Generated files

Never edit these by hand; change the generator and run it.

| Files | Generator | Regenerate | CI checks |
|---|---|---|---|
| `src/generated/math_constants.h`, `math_constants_float.h` | `tools/gen_math_constants.py` (family file) | `python3 tools/gen_math_constants.py` | `--check` |
| `src/generated/color_matrices.h` | `tools/gen_color_matrices.py`, from CSS Color 4's `conversions.js` in 80-digit decimal | `python3 tools/gen_color_matrices.py` | `--check` |
| `test/generated/timing_cases.h` | `tools/oracle/timing_oracle.py`, Web Animations' steps in Python | `python3 tools/oracle/timing_oracle.py` | `--check` |
| `test/generated/player_cases.h` | `tools/oracle/player_oracle.py`, Web Animations' player procedures in Python | `python3 tools/oracle/player_oracle.py` | `--check` |
| `test/generated/exact_cases.h` | `tools/oracle/exact_oracle.py`, timing and crossing counts in exact rationals | `python3 tools/oracle/exact_oracle.py` | `--check` |
| `test/generated/zoom_cases.h` | `tools/oracle/zoom_oracle.py`, scales and the zoom in 60-digit decimals | `python3 tools/oracle/zoom_oracle.py` | `--check` |
| `test/generated/easing_cases.h` | `tools/oracle/easing_oracle.py`, CSS's `steps()`, `linear()` and `cubic-bezier()` exactly | `python3 tools/oracle/easing_oracle.py` | `--check` |
| `test/generated/cycle_cases.h` | `tools/oracle/cycle_oracle.py`, a repeat delay's cycles where the position passes the doubles, with an exponent without bounds | `python3 tools/oracle/cycle_oracle.py` | `--check` |
| `test/generated/rival_easing.h`, `rival_spring.h`, `rival_inertia.h`, `rival_spline.h`, `rival_monotone.h`, `rival_zoom.h`, `rival_color.h`, `rival_stagger.h`, `rival_position.h`, `rival_timing.h` | `tools/oracle/rivals.mjs`: GSAP 3.15.0, tween.js 25.0.0, Motion's springs and inertia, three.js 0.187.0's Catmull-Rom curves, d3-shape 3.2.0's monotone curves, d3-interpolate 3.0.1's zoom and CSS Color 4's `conversions.js` under Node | `tools/oracle/run-in-container.sh fetch`, then `tools/oracle/run-in-container.sh rivals` | by hand, `--check` |
| `test/generated/fuzz_seeds_<target>.h` | `tools/fuzz_seeds.py`, a minimized corpus | `python3 tools/fuzz_seeds.py write <target> <corpus>` | no |

The rivals' code and Chromium run only through `tools/oracle/run-in-container.sh`, never on the host:

- `fetch` runs on the host and only downloads. It gets each package by `npm pack` at its pinned version, which runs none of its scripts, and CSS Color 4's sample files, and refuses any whose hash is not the pinned one.
- `rivals` runs the oracle on what was fetched. `rivals --check` compares its output with `test/generated` instead.
- `fetch-chromium` runs on the host and only downloads too: the Chrome for Testing 153.0.8010.12 zip that Playwright 1.63.0 caches as Chromium 1243, refused unless its hash is the pinned one, unpacked where `chromium` reads it.
- `chromium PAGE.html` loads one local page in Playwright 1.63.0's Chromium 1243 and prints the text of its `#out` once that starts with `DONE`. That is how a claim about what Chrome computes is checked.

Each run is a throwaway container from an image pinned by digest. It has no network, a read-only root, every capability dropped, no new privileges, an unprivileged user, and bounded memory, CPUs and processes. The script, the packages, the committed headers, the page and the browser are mounted read-only. The only writable mounts are an empty output folder and a `/tmp` in memory. The wrapper prints the output folder; copy its headers into `test/generated` by hand and review the diff. Nothing the rivals run is kept in the repository or linked into the library. CI runs one of them: the nightly `chromium` job fetches the browser and runs the pages of `tools/oracle/timing_page.py` and `tools/oracle/easing_page.py` ([checks.md](checks.md)). The rivals stay by hand.

## Code size

`tools/code_size.py` measures the code a program links, by the parts it uses: a program taking the address of every public function of a part's headers, linked against a Release static library with unused sections dropped, its `.text` less an empty program's.

```sh
cmake --preset linux-gcc-14 && cmake --build --preset linux-gcc-14
python3 tools/code_size.py out/linux-gcc-14/libmaul-tween.a --budget
python3 tools/code_size.py out/linux-gcc-14/libmaul-tween.a --map clips   # what links a part in
```

The parts are the curves (easing, sampling, springs), the values (interpolation, paths, timing), the transitions (a context, targets, transitions) and the clips (clips, players, events). Each has a budget in the script, about 6% over its size when the budget was set and moved since only by what a pull request states, for GCC 14 on x86-64; about 12 kB of each is the library's own elementary functions. `--budget` fails past one. A budget is raised only with a reason given in the pull request.

## Benchmarks

`out/<build>/maul-tween_bench` measures, on fixed inputs: 64,000 eased number transitions created and updated (with and without the changed-target report), one sample of a cubic bezier, a spring and Penner's easings, 1,000 clip players of four tracks in a repeating timeline (in step, and spread 1 ms apart, where no player shares another's samples), and one sample of each values case. It prints the best of five runs, and with an earlier run's output saved to a file as its argument, each result's ratio to it. Timings are never a CI gate. To measure a change, build the base and the change in Release with the same compiler, run each pinned to one core (`taskset -c 2`) on a quiet machine several times, and give both numbers in the pull request. `--count` runs one case for an instruction counter (`perf stat -e instructions`), which is steadier than time on a shared machine.

`tools/oracle/speed_page.py` times the bench's two updates in GSAP 3.15.0 and the browser's Web Animations, in the pinned Chromium: 64,000 numbers eased quad out from 0 to 100 over a second, and 1,000 timelines of four three-keyframe tracks repeating every second, in step and spread. GSAP seeks a paused timeline holding the tweens or timelines; Web Animations, which writes no number without an element, seeks an animation without a timeline per number, reads its eased progress with `getComputedTiming()`, and makes the number from it. It runs by hand, never in CI:

```sh
tools/oracle/run-in-container.sh fetch && tools/oracle/run-in-container.sh fetch-chromium
python3 tools/oracle/speed_page.py write /tmp/mtwn-speed
tools/oracle/run-in-container.sh chromium /tmp/mtwn-speed/speed.html > /tmp/speed.txt
taskset -c 2 out/linux-gcc-14/maul-tween_bench > /tmp/bench.txt
python3 tools/oracle/speed_page.py report /tmp/speed.txt /tmp/bench.txt
```

Each side is timed on its own clock and takes the best of 50 updates; the browser's coarse clock is read around as many updates as take 2 ms. A case where Maul Tween is slower than either is a performance issue.

## Fuzzing

```sh
cmake -B out/fuzz -G Ninja -DCMAKE_C_COMPILER=clang-20 -DMAUL_TWEEN_FUZZ=ON
cmake --build out/fuzz
python3 tools/fuzz_seeds.py extract api out/corpus-api
./out/fuzz/fuzz_api -max_total_time=300 out/corpus-api
```

`fuzz_api` drives the public API from bytes (clips built node by node, their starts, durations and delays at the doubles' ends too, players under controls, transitions and updates) on a context alone, on a task system, counting every record, and grown as it runs (onto the task system and off it, to larger capacities, between controls and an update, with changes still to report, and after an update, with records still queued), which must agree bit for bit. `fuzz_values` drives the values layer with ordinary and wild parameters (huge, tiny, infinite, NaN): whatever a function accepts, its results are finite, or at least not NaN where the inputs had none, and each also meets an oracle that can fail (an easing called monotonic never decreases in its mode, a color far past its ends keeps each channel's sign, a timing keeps Web Animations' ranges, a refusal leaves its output). `fuzz_fit` fits easings to `linear()` at drawn tolerances, kept apart because a fit at its limit costs a thousand times the rest.

Always pass `-max_total_time`, and stop what you started. A crash becomes a test: the minimized input (`-minimize_crash=1`) goes into `test/fuzz_regressions/<target>/` as a `.bin` file. `fuzz_seeds.py write` adds those files to every corpus it records, and so to the seeds header the target's CTest replay runs, so no merge drops them.

## Debugging a failure

- **A red CI cell.** A failed test cell uploads its ctest logs as `logs-<preset>` for a week (`gh run download <run> -n logs-<preset>`); a fuzz job that finds something uploads only `fuzz-sealed-<target>`: the finding and its log sealed with age to the maintainers' key (`tools/fuzz_recipient.txt`), with nothing readable in it or in the job's log. The same preset reproduces it here: `cmake --preset <preset> && cmake --build --preset <preset> && ctest --preset <preset> -R '^<suite>$' --output-on-failure`.
- **A fuzz finding.** From CI, the key's holder opens the sealed artifact (`gh run download <run> -n fuzz-sealed-<target>`, then `age -d -i KEY NAME.tar.age | tar -xf -`). The fuzz target run on the one input replays it and stops: `./out/fuzz/fuzz_values <input>`. `-minimize_crash=1 -max_total_time=60` shrinks it before it goes into `test/fuzz_regressions/<target>/`.
- **A broken assertion.** `MTWN_ASSERT` traps where the check fails; `gdb -batch -ex run -ex bt --args out/<preset>/test_<suite>` prints the stack.
- **Bits that differ under a host's floating-point setting.** `test_hosts` names the case (`easings: bits differ`); the case's calls are the ones to look at, each run under every rounding mode the platform has, with the flush bits off and on where it has them (eight settings on x86 and AArch64).
- **A moved determinism hash.** `test_determinism` holds one hash for its whole scenario and names no part. Given any argument, it prints the hash it got, so the change that moved it is found by building commits and comparing.
- **The i686 preset on a host without 32-bit C libraries.** It runs in the CI image of `ci.yml`'s pin, on a copy of the tree:

  ```sh
  mkdir <dir> && git archive HEAD | tar -x -C <dir>
  docker run --rm -v <dir>:/src -w /src ghcr.io/rawframe-project/ci-cpp:<pin> sh -c \
    'cmake --preset linux-i686-gcc-14 && cmake --build --preset linux-i686-gcc-14 && ctest --preset linux-i686-gcc-14'
  ```

- **ThreadSanitizer and MemorySanitizer in docker.** Where docker's seccomp blocks `personality(ADDR_NO_RANDOMIZE)`, neither starts in the image: run the `linux-clang-20-tsan` and `linux-clang-20-msan` presets on the host, or add `--security-opt seccomp=unconfined`.
- **Where an uninitialized value came from.** The `linux-clang-20-msan` preset tracks no origins, to keep its cell fast. To see where a reported value was created, configure it again with `-fsanitize-memory-track-origins=2` added to `CMAKE_C_FLAGS`, in a tree of its own: `cmake --preset linux-clang-20-msan -B out/msan-origins "-DCMAKE_C_FLAGS=-fsanitize=memory -fsanitize-memory-track-origins=2 -fno-omit-frame-pointer"`.
- **A part over its code budget.** `python3 tools/code_size.py out/linux-gcc-14/libmaul-tween.a --map PART` shows which object files link it in.

## Shared family files

Every file that also exists under `maul/files/` in the organization's `.github` repository, and the renamed ones its `maul/libraries.txt` names for this library, is synced from there. A change to one is made there first, then taken here with `python3 ../../.github/maul/family_sync.py --write maul-tween`; `--check maul-tween` reports any difference.
