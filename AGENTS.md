# Maul Tween

A C library of easing, springs, tweens and timelines driven by the host's clock: curves with no owner, and a context of targets that transitions and clip players write. [overview.md](docs/internals/overview.md) explains how the parts fit, and [maul-conventions.md](docs/internals/maul-conventions.md) has the Maul family's rules. Tests, documentation and pull requests follow the [repository standard](https://github.com/Rawframe-Project/.github/blob/main/docs/repository-standard.md).

It never compromises on:

1. **Same bits everywhere,** whatever the host's floating-point environment.
2. **Host time and memory.** Nothing runs by itself or reads a clock; a context is one block, and an update never allocates.
3. **Hostile input.** A refused call returns a status and changes nothing, in every build.
4. **Exact events.** Every crossing between two updates is counted, however far time moved.
5. **Small to link.** A program of transitions links no clip code, and each part stays within its budget in `tools/code_size.py`.

## Commands

```sh
tools/check.sh quick                             # what the pre-push hook runs; builds nothing
tools/check.sh changed                           # adds clang-tidy and the tests the changes reach
tools/check.sh pr                                # what the pull request check runs; full goes further
cmake --preset linux-clang-20-asan && cmake --build --preset linux-clang-20-asan
ctest --preset linux-clang-20-asan -L player     # one suite: test/test_<label>.c
```

CI is the full check: before a push, run the tests the change reaches, not a whole tier.

## What to know before a change

- **Float environment.** A public function that computes enters the library's environment around a `MTWN_NOINLINE` worker; the library's own calls go to the worker. A wrapped function gets a call in `test/test_hosts.c`.
- **Clips stay out.** Players reach the update only through the function table their first player installs; `context`, `target`, `transition` and `update` never include clip code.
- **Defs.** Every def comes from its inline default. A new field changes the def's layout, and so the ABI; public structs have no reserved fields.
- **Outputs on failure.** A call on a context clears its outputs before it checks anything but its busy state; a call without a context leaves them as they were. The header of every out-parameter says which.
- **Busy context.** A function that takes the context non-const enters and leaves its busy state, so host code calling back in is refused.
- **Generated files** (`src/generated/`, `test/generated/`) come from `tools/` ([development.md](docs/operations/development.md#generated-files)).
- **Shared family files.** A file that also exists under `maul/files/` in the organization's `.github` repository, or that `maul/libraries.txt` there names for this library, is synced from it. Change it there first.

## Testing

- Exactness is checked against an independent reference: long double formulas, `tools/oracle/`, or a rival's committed output. A bound comes from the definition, not from what the code gives.
- Implementations that must agree (serial and on tasks, sharing on and off) run on twin contexts, compared bit for bit.
- `test/test_determinism.c` holds one hash over every part. A change that moves it says why.
- A switch or count only a test needs goes through `src/test_hooks.h`, which is never installed.

## Pull requests

Scopes: `easing`, `spring`, `value`, `path`, `timing`, `context`, `transition`, `clip`, `player`, `event`, `math`, `bench`, `build`, `family`.

A change of results (any bit of a value, velocity or record) says so and names who sees it.
