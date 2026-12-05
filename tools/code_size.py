#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Sirac Ozmen
#
# The code a program links, by the parts of the library it uses:
# for each part, a program that takes the
# address of every public function its headers declare is linked against
# a built static library with unused sections dropped, and its .text,
# less an empty program's, is the part's size. The parts are the public
# headers, grouped; every public function must fall in one.
#
#   python3 tools/code_size.py build/libmaul-tween.a [--cc gcc-14]
#       [--map PART] [--budget]
#
# --map PART also prints that part's code by the library's object files,
# read from the linker's map: what links it in. --budget fails when a
# part is over its budget, for a library built in Release with GCC 14 by
# default options; growth past one is a decision, stated in its pull
# request. It fails too when a budget is set more than GROWTH over the
# part's size when the budgets were set, unless RAISED names the part with
# the reason.

import argparse
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
INCLUDE = os.path.join(ROOT, "include", "maul-tween")

PARTS = [
    ("curves", ["easing.h", "sample.h", "spring.h"]),
    ("values", ["interpolate.h", "path.h", "timing.h"]),
    ("transitions", ["base.h", "context.h", "target.h", "transition.h"]),
    ("clips", ["clip.h", "player.h", "event.h"]),
]

# Each part's budget in bytes, about 6% over its size when it was set;
# the curves' moved by what the float environment's wrappers cost, the
# whole library's by what an overflowing start's exact settling time
# costs, the values' and the whole library's by what refusing a timing
# whose active duration or cycle overflows costs, and every part's by what
# checking springs and decays, then easings, where they enter costs, the
# transitions', the clips' and the whole library's by what copying
# linear() points into a context costs, the values', the clips' and the
# whole library's by what checking paths and tracks costs, the values' by
# what checking punches, shakes and the rubber band costs, every part's by
# what redoing a settling time's underflowed bound costs, every part but
# the values' by what keeping a decay within the doubles costs, the
# values', the clips' and the whole library's by what counting a start's
# cycles past the doubles costs, the transitions' by what reading a null
# context's counts as 0 costs, the curves' by what checking a rough
# easing's points before writing them costs, the curves' and the
# transitions' by what a circ that never steps down costs, the clips' and
# the whole library's by what a timeline's cubic bezier that never
# decreases costs, every part's by what keeping a spring's sample within
# its tolerances from its settling time costs, the transitions', the
# clips' and the whole library's by what taking a host easing's NaN as
# its progress and counting it as misuse costs, the values', the
# transitions', the clips' and the whole library's by what keeping each
# channel's sign in an Oklab or OkLCh color far past its ends costs, the
# curves' by what checking where an in-out or out-in easing's halves meet
# costs, and the clips' and the whole library's by what holding an endless
# node past the doubles in its crossing counts costs, then by what counting
# a sweep's crossings between its two ends costs, then by what naming an
# iteration record's iteration across a boundary between doubles costs,
# then by what counting crossings from exact positions costs, then by what
# keeping those counts exact past 2^53 costs, the values' by what
# letting the before phase's iterations run past the last costs, and
# every part's by what rounding a linear() sample once costs, then the
# values', the clips' and the whole library's by what an inline floor in
# the timing costs, and the clips' by what a sample taking a timeline's
# times from the sweep before it costs, then by what a sweep taking a
# player's first timelines' times at its start from the sweep before
# costs, then the clips' and the transitions' by what a track fading in
# from what lies under it costs, the transitions' in the context's plan
# of the larger staged track results, then the clips' by what a keyed
# span costs, then by what recording a node's end before its next start
# at one time costs, then by what ordering them from its state just
# before costs.
BUDGETS = {
    "curves": 38300,
    "values": 73900,
    "transitions": 75100,
    "clips": 190900,
    "everything": 211600,
}


# Each part's size in bytes when the budgets were last set, the ceiling
# GROWTH over it a budget may not pass, and the parts whose ceiling a
# pull request raised past it, with the reason.
RELEASED = {
    "curves": 25049,
    "values": 56665,
    "transitions": 59929,
    "clips": 144361,
    "everything": 160985,
}
GROWTH = 0.10
RAISED = {
    "curves": "every public call that computes enters the float environment through a "
    "wrapper of its own, 0.8 kB here with -fno-math-errno, and every call taking a spring "
    "or a decay checks it, 1.6 kB, every call taking an easing, 2.0 kB, a spring's "
    "settling time redoes a bound that underflowed, 1.2 kB, a decay keeps its times "
    "and samples within the doubles on the way, 1.3 kB, and a rough easing checks its "
    "points before it writes them, 0.3 kB, circ never steps down, 0.2 kB, a spring's "
    "settling time keeps its sample within the tolerances, 3.2 kB, and the monotonic check "
    "samples an in-out or out-in easing where its halves meet, 0.1 kB, and a linear() sample "
    "carries each step's error and rounds once, 0.7 kB",
    "values": "every call taking a spring, a decay or an easing checks it, 2.5 kB, every "
    "call taking a path or a track, 1.4 kB, a punch, a shake or the rubber band's "
    "arguments, 0.4 kB, a zoom's share far past its ends, 0.4 kB, a color, rotation, "
    "scale or zoom mix, 2.0 kB, a timing's computation checks it, 0.1 kB, a spring's "
    "settling time redoes a bound that underflowed, 1.2 kB, a timing counts a "
    "start's cycles past the doubles, 0.6 kB, a spring's settling time keeps its sample "
    "within the tolerances, 3.2 kB, an Oklab or OkLCh color far past its ends keeps each "
    "channel's sign, 0.9 kB, a linear() segment's sample is held at its point, 0.1 kB, and "
    "the before phase's iterations run past the last where the end time cuts a negative "
    "delay short, as Level 1 and browsers have them, 0.1 kB, and a linear() sample carries "
    "each step's error and rounds once, 0.7 kB, and a timing's floor is inline, 0.3 kB",
    "transitions": "every call taking a spring, a decay or an easing checks it, 3.7 kB, "
    "a transition copies its linear() points, 0.6 kB, a spring's settling time redoes a "
    "bound that underflowed, 1.2 kB, a decay keeps its times and samples within the "
    "doubles on the way, 1.3 kB, the context's counts read 0 for a null context, 0.1 kB, "
    "circ never steps down, 0.2 kB, a spring's settling time keeps its sample within "
    "the tolerances, 3.2 kB, a host easing's NaN is taken as its progress and counted "
    "as misuse, and its infinity keeps equal ends, 0.3 kB, and an Oklab or OkLCh color far "
    "past its ends keeps each channel's sign, 0.8 kB, and a linear() sample carries each "
    "step's error and rounds once, 0.7 kB, and the context plans larger staged track "
    "results for a track that fades in, 0.1 kB",
    "clips": "a track's sample checks its segment's color or rotation mix, 1.1 kB, a "
    "timing's computation checks it, 0.1 kB, a spring's settling time redoes a bound that "
    "underflowed, 1.2 kB, a decay keeps its times and samples within the doubles on the "
    "way, 1.3 kB, a timing counts a start's cycles past the doubles, 0.6 kB, and the "
    "enumerations are int32_t, read in wider fields of the structs a clip's player walks, "
    "1.4 kB, a timeline's cubic bezier never decreases, 4.1 kB, a spring's settling time "
    "keeps its sample within the tolerances, 3.2 kB, a host easing's NaN is taken as its "
    "progress and counted as misuse for each player's track, 1.1 kB, an Oklab or OkLCh "
    "color far past its ends keeps each channel's sign, 0.8 kB, the crossing count holds "
    "an endless node past the doubles, 0.4 kB, a sweep's crossings are counted between "
    "its two ends, 2.9 kB, an iteration record names its iteration across a boundary "
    "between doubles, 0.6 kB, the crossing count takes exact positions, offsets from "
    "a timing's first iteration, 4.5 kB, and it keeps its counts as double-doubles, exact "
    "past 2^53, 3.0 kB, and a linear() sample carries each step's error and rounds once, "
    "0.7 kB, a timing's floor is inline, 0.3 kB, a sample takes a timeline's times from "
    "the sweep before it, 0.7 kB, and a sweep takes a player's first timelines' times at its "
    "start from the sweep before, 0.3 kB, a track fades in from what lies under it, "
    "3.2 kB, a span gives keyed start and end records, 0.8 kB, and a node left and entered "
    "at one time records its end first, 0.3 kB, and a node's start and end at one time "
    "follow from its state just before, 0.8 kB",
    "everything": "the raises of the parts above",
}


def check_ceilings():
    for name, budget in BUDGETS.items():
        ceiling = RELEASED[name] * (1.0 + GROWTH)
        if budget > ceiling and name not in RAISED:
            sys.exit("code_size.py: the %s budget, %.1f kB, passes %.0f%% over its %.1f kB when "
                     "the budgets were set; RAISED names a part raised past it, with the reason" %
                     (name, budget / 1000.0, GROWTH * 100.0, RELEASED[name] / 1000.0))


def functions(header):
    text = open(os.path.join(INCLUDE, header), encoding="utf-8").read()
    return re.findall(r"MTWN_API\s[^(;]*?\b(mtwn\w+)\s*\(", text)


def check_parts():
    named = {h for _, headers in PARTS for h in headers}
    present = {h for h in os.listdir(INCLUDE) if h.endswith(".h")}
    missing = sorted(h for h in present - named if functions(h))
    if missing:
        sys.exit("code_size.py: headers in no part: " + ", ".join(missing))


def host(names, path):
    with open(path, "w", encoding="utf-8") as out:
        for name in names:
            out.write("extern void %s(void);\n" % name)
        out.write("volatile unsigned long sink;\nint main(void)\n{\n")
        for name in names:
            out.write("    sink += (unsigned long)&%s;\n" % name)
        out.write("    return 0;\n}\n")


def text_size(cc, library, names, work, map_path=None):
    source = os.path.join(work, "host.c")
    program = os.path.join(work, "host")
    host(names, source)
    command = [cc, "-O2", "-w", source, library, "-lm", "-Wl,--gc-sections", "-o", program]
    if map_path:
        command.append("-Wl,-Map=" + map_path)
    subprocess.run(command, check=True)
    sections = subprocess.run(["size", "-A", program], check=True, capture_output=True,
                              text=True).stdout
    for line in sections.splitlines():
        if line.startswith(".text "):
            return int(line.split()[1])
    sys.exit("code_size.py: no .text in the program")


def by_object(map_path):
    sizes = {}
    lines = open(map_path, encoding="utf-8").read().split("\n")
    for k, line in enumerate(lines):
        if not line.startswith(" .text"):
            continue
        fields = line.split()
        if len(fields) < 4 and k + 1 < len(lines):
            fields = fields[:1] + lines[k + 1].split()
        if len(fields) < 4 or not fields[2].startswith("0x"):
            continue
        member = re.search(r"\((\w+)\.c\.o\)$", fields[3])
        if member:
            sizes[member.group(1)] = sizes.get(member.group(1), 0) + int(fields[2], 16)
    return sorted(sizes.items(), key=lambda item: -item[1])


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("library")
    parser.add_argument("--cc", default="gcc-14")
    parser.add_argument("--map", choices=[name for name, _ in PARTS] + ["everything"])
    parser.add_argument("--budget", action="store_true")
    args = parser.parse_args()
    over = []
    check_parts()
    rows = [(name, [f for h in headers for f in functions(h)]) for name, headers in PARTS]
    rows.append(("everything", [f for _, names in rows for f in names]))
    with tempfile.TemporaryDirectory() as work:
        empty = text_size(args.cc, args.library, [], work)
        for name, names in rows:
            map_path = os.path.join(work, "host.map") if args.map == name else None
            size = text_size(args.cc, args.library, names, work, map_path) - empty
            print("%-12s %3d functions %8.1f kB" % (name, len(names), size / 1000.0))
            if size > BUDGETS[name]:
                over.append("%s %.1f kB over its %.1f kB" % (name, size / 1000.0,
                                                             BUDGETS[name] / 1000.0))
            if map_path:
                for member, bytes_ in by_object(map_path):
                    print("    %-18s %7d" % (member, bytes_))
    if args.budget and over:
        sys.exit("code_size.py: " + "; ".join(over))
    if args.budget:
        check_ceilings()


if __name__ == "__main__":
    main()
