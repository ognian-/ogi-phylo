"""Rebuild outside CMake, check all batch digests and audit multi-mask edge cases."""

import argparse
import json
import random
import shlex
import subprocess
from pathlib import Path
from tempfile import TemporaryDirectory

from directed_geometry import check
from shift_temporal import MODES, encode, evaluate, oracle, ref, rooted, roster, sha
from shift_temporal_report import read


def compile_driver(build, run):
    source = next(
        item
        for item in json.loads((build / "compile_commands.json").read_bytes())
        if item["file"].endswith("larch3_joint_temporal.cpp")
    )
    cmd = shlex.split(source["command"])
    subprocess.run(
        [
            *cmd[: cmd.index("-o")],
            "-Werror",
            Path(__file__).with_name("shift_temporal.cpp"),
            source["file"],
            "-o",
            run,
            "-Wl,--gc-sections",
            "-nodefaultlibs",
            build / "libogi/common/libogi_io.a",
            build / "libogi/common/libogi_memory.a",
            "-lgcc",
            "-lc",
        ],
        check=True,
    )


def extra(driver):
    rng = random.Random(9203)
    count = 0
    for n in (6, 11):
        for size in (1, 63, 64, 65, 129, 1025):
            for alphabet in ("ACGT", ref.ALPHABET[1:]):
                names = list(map(str, range(n)))
                x = {
                    "leaves": {
                        k: "".join(rng.choices(alphabet, k=size)) for k in names
                    },
                    "reference": "".join(rng.choices(alphabet, k=size)),
                }
                batch = []
                for _ in range(3):
                    parts = names[:]
                    while len(parts) > 1:
                        a = parts.pop(rng.randrange(len(parts)))
                        b = parts.pop(rng.randrange(len(parts)))
                        parts.append((a, b))
                    batch.append(parts[0])
                raw = encode(x, batch)
                rows, _ = evaluate((driver, "additional", raw))
                count += len(rows)
    print("extra", count)


def exception(raw):
    lines = raw.decode().splitlines()
    n = int(lines[0].split()[1])
    score = ref.score_function(
        {
            "reference": lines[1],
            "leaves": {str(i): row for i, row in enumerate(lines[2 : n + 2])},
        }
    )
    start = rooted(list(map(int, lines[n + 2 + 2].split())), n)[-1]
    paths = oracle(start, score)
    print("7719311/test-035 index 2", score(start))
    print("index first local best")
    for i, (u, v, _, local, _) in enumerate(paths):
        print(i, score(u), local, score(v))


def replay(q, driver):
    calls = read(q / "temporal/calls.tsv")
    expected = {(e["case"], e["policy"]): e for e in calls}
    for key, raw in roster(q):
        if key == "7719311/test-035":
            exception(raw)
        for policy, num in MODES.items():
            row = expected.pop((key, policy))
            actual = subprocess.check_output([driver, str(num)], input=raw)
            check(
                row["input"] == sha(raw) and row["output"] == sha(actual),
                "changed batch",
            )
    check(not expected, "incomplete replay")
    print("batches", len(calls))
    extra(driver)


if __name__ == "__main__":
    cli = argparse.ArgumentParser()
    cli.add_argument("archive", type=Path)
    cli.add_argument("build", type=Path)
    args = cli.parse_args()
    with TemporaryDirectory() as tmp:
        exe = Path(tmp) / "run"
        compile_driver(args.build.resolve(), exe)
        replay(args.archive.resolve(), exe)
