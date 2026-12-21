# Checks

What verifies a change, locally and in CI, and the time each may take.

## Locally

`tools/check.sh` runs the checks in four tiers; each includes the one before it. Its builds are the CI cells' presets from `CMakePresets.json`, in `out/<preset>`; the other trees go to `out/check-*`, each with its log beside it.

| Tier | Runs | Budget |
|---|---|---|
| `quick` | The source, module, length, API documentation, snippet and test hygiene rules (with the hygiene check's self-test), the organization's documentation check, and `clang-format` on the changed C files. It builds nothing. | under 30 seconds |
| `changed` | Also clang-tidy twice (below) on the changed files of the `pr` tier's set (`src/*.c`, none when no source changed), and the `linux-clang-20-asan` preset (assertions on) with the CTest labels the changed files reach. | under 2 minutes |
| `pr` | Every rule on every file, the generators and oracles with `--check`, clang-tidy twice (below), the `linux-gcc-14` preset, the code size budgets, the `linux-clang-20-asan` preset, and 10 seconds of fuzzing per target. | under 10 minutes |
| `full` | Also 60 seconds per fuzz target and every other Linux preset: ThreadSanitizer, MemorySanitizer, the shared library with the package test, 32-bit x86, Clang Release, and `linux-clang-20-nightly`, which runs the nightly scenes too. | under 20 minutes |

Every preset a tier runs has its configured tests checked for a label (`check_test_hygiene.py --ctest`) before it builds. The pre-push hook runs `quick` (`git config core.hooksPath tools/hooks`, once per checkout). CI is the full check, and nothing merges until it is green, so before a push build what changed and run the tests it reaches, which `changed` does. In the workspace, run `changed`, `pr` and `full` through the workspace's heavy-job wrapper.

## In CI

`.github/workflows/ci.yml` runs on every pull request, on every push to `main` and every night. The Linux jobs run in the organization's CI image, pinned by digest, and install nothing. The ruleset requires only its `required` job, which passes when every other job passed or was skipped, and the title check.

| Job | What it guards |
|---|---|
| `changes` | Whether a pull request changes anything beyond documentation; when it does not, the build jobs are skipped. |
| `docs` | The organization's documentation check, run by its action from the pinned commit of `.github`, so the pin fixes the rules: allowed files, the em dash, record numbers, page sizes, links. |
| `zizmor` | The workflows: injection, persisted credentials, permissions, unpinned actions. |
| `checks` | `clang-format`, the family's source rules, the module graph, lengths, API documentation, documentation snippets, test hygiene (no sleeps, wall clocks, retries or unexplained skips, and every test of the static and the shared configuration labeled), that the documentation site builds, that the Python generators and oracles reproduce `src/generated/` and `test/generated/`, clang-tidy twice (below), and each part's code size against its budget. It runs on documentation changes too. |
| `build` | One call of the organization's `cpp.yml` per preset: GCC 14 (which builds every part: the library, every test, the samples and the bench) and Clang 20 in Release, Clang with AddressSanitizer and UBSan (each test repeated up to three times on a pull request, so a flaky one fails before it merges), Clang with ThreadSanitizer, Clang with MemorySanitizer, the shared library with the package test, 32-bit x86 with SSE2, AArch64 on an Arm runner, macOS and `clang-cl` on Windows. All build with warnings as errors and leave out the tests labeled `nightly`. ccache is restored on every run and saved only from `main`. |
| `nightly` | On `main` and at night only: the `linux-clang-20-nightly` preset, every test with the large random scenes. |
| `chromium` | At night and on a manual run only: Web Animations timing and CSS Easing in Chrome for Testing 153. `tools/oracle/run-in-container.sh fetch-chromium` downloads the browser and refuses it unless its hash is the pinned one, and `tools/oracle/timing_page.py` and `tools/oracle/easing_page.py` run their cases in the oracle's container and compare them with the oracles', failing on any difference but Chromium's known departures ([timing.md](../internals/timing.md#checked-by-an-independent-implementation), [easing.md](../internals/easing.md#checked-against-css)). |
| `msvc-headers` | Every public header compiled by MSVC's `cl` as C17 and C++17 with `/W4 /WX`. |
| `fuzz` | Each fuzz target through `tools/fuzz_target.sh`: 30 seconds on a pull request, 2 minutes on `main` and 10 minutes at night, each from the committed seeds and the corpus the Actions cache carries; a pull request reads the cache and never saves to it. On `main` and at night a run that found nothing minimizes the corpus through `tools/fuzz_target.sh --merge` and saves it, unless the merge met a finding, which it reports the same way. A finding prints a report of its kind and its sanitizer lines, never its input or its file name. The script seals the finding and the log with age to the maintainers' key in `tools/fuzz_recipient.txt`, and a failed job uploads only that sealed file as the artifact `fuzz-sealed-<target>`, kept 7 days; a maintainer with the key opens it and replays the finding. |
| `web` | The library and its tests under Emscripten and Node, and the size of the static library. The image has no Emscripten, so this job uses the runner and the emsdk action, pinned to one Emscripten version, which moves only in a pull request of its own. |
| `prune-caches` | On `main` only, last, after `build`, `nightly` and `fuzz` whatever they gave: the organization's `cache-prune.yml` deletes every cache entry of `main` that a newer save replaced, one whose key ends in a commit or a run id, keeping the newest of each key. Without it the ccache and Mesa entries saved for each commit fill the repository's 10 GB within hours, and GitHub then evicts the fuzz corpus first. A pull request skips it. |

MemorySanitizer catches a read of memory never written, which AddressSanitizer does not see, such as a validator comparing against a result it never got. Its cell tracks no origins, which make the suite about 1.7 times as slow. To see where a reported value came from, reproduce it locally with `-fsanitize-memory-track-origins=2` ([development.md](development.md#debugging-a-failure)).

`pr-title.yml` checks that the pull request title is a conventional commit with a scope from `AGENTS.md`, and `pr-gate.yml` closes a pull request from outside the organization unless it closes an issue labeled `accepted`. `codeql.yml` runs CodeQL on every pull request and on `main`, building with GCC 14 (an advanced setup, since the default one builds with the runner's GCC 13). `pages.yml` publishes the documentation site from `main`. `scorecard.yml` grades the repository's security practices weekly for the README badge, and Dependabot proposes updates of the pinned actions once a week in one pull request.

clang-tidy runs twice in `checks` and in the `pr` tier, and on the changed sources in the `changed` tier, each time on the `linux-clang-20` preset. The first run is in Release, where `NDEBUG` compiles every `MTWN_ASSERT` to a `sizeof`; the second is in Debug, with the assertions live. Each run hides findings the other shows:

- A value read only by an assertion is a dead store once the assertion compiles out. Branch on the value instead.
- A live assertion's condition counts toward its function's cognitive complexity. Move a compound condition into a predicate.

Only the `build` cells restore a ccache, and `main` keeps the newest entry of each, since `prune-caches` deletes the ones it replaced. The jobs outside `cpp.yml` do not, since a cache would cost more than it saves. The fuzz targets and the size build compile in 1 to 3 seconds, while restoring and saving a cache takes 1 to 5 seconds a step. clang-tidy itself never goes through a compiler cache. `web`'s build of about 50 seconds is mostly linking, `wasm-opt` for each test, which ccache does not cache. `msvc-headers` compiles a few headers, and its runner has no ccache. CodeQL must never build through ccache: a cache hit skips the compiler, so CodeQL's tracer would not see that code.

## Tests

Each suite in `test/` is one executable, registered with CTest under its name and labeled with it; the fuzz targets' replays are `fuzz_api`, `fuzz_values` and `fuzz_fit`, the samples are labeled `samples`, the package test `package`, and `exports`, in Linux shared builds, checks that the library exports the public functions and nothing else. No test reports itself skipped; a test preset that finds no test fails, and so does a CI cell where a test is skipped or not run.

The large random scenes carry the label `nightly` as well as their suite's, and the pull request presets leave them out:

- `clip_tasks_twins` and `sweep_twins` play random scripts on twin contexts (serial and on tasks, shortcuts on and off).
- `clip_step_crowd` runs the bench's crowd of players in step with the sharing on and off.
- `crossing_oracle_0` to `_2` take every one of the crossing oracle's 3,000 trials.

A suite's dense sweeps carry the label `dense`. Every cell runs them, the WebAssembly job and ThreadSanitizer included, except `linux-clang-20-asan`, the pull request's slowest; the nightly run takes them under AddressSanitizer:

- `easing_dense`, `spring_dense` and `path_length_dense` sweep ten times as finely and measure 20 random paths.
- `crossing_passed` takes all 2,000 trials of the passed levels.
- `fuzz_fit_dense` replays 50 random fits.
- `clip_tasks_threads` runs every seed of the groups on real threads.

The AddressSanitizer cell and `tools/check.sh changed` run each suite's fixed cases with sweeps a unit test can afford, a thirtieth of the oracle's trials and a fifth of the passed levels' trials. The fuzz job compares the serial, tasked and record-counting contexts on every input.

## Budgets

Over a budget, tests are pruned or merged before anything else is added. The pull request check takes about 5 minutes of wall time, most of it the slowest build cell and the fuzz job; the run on `main` adds the nightly cell.
