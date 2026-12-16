"""Measure the delayed native effect of six-tip panels under fixed growth."""

import argparse
import json
import shutil
import subprocess
from pathlib import Path
from time import monotonic

import memory_debit as study
from construct_records import encode, require, sha
from memory_growth import stats


def replay(root, binary, name, mode):
    d = root / "debit"
    dest = root / "continued" / mode / name
    dest.mkdir(parents=True)
    source = root / "growth/main" / name
    data = json.loads((d / (name + ".json")).read_bytes())
    for k in ("base.txt", "points.txt", "source.pb", "prior.txt"):
        if k in data["pins"]:
            require(
                sha((source / k).read_bytes()) == data["pins"][k],
                "changed starting file",
            )
        shutil.copy(source / k, dest / k)
    orders = json.loads((d / "choices.json").read_bytes())[name]
    ids = orders[mode] if mode != "all" else range(study.COUNT)
    b = json.loads((d / (name + "-labels.json")).read_bytes())
    lines = []
    for k in ids:
        a = data["actions"][k]
        if b[k] == 0:
            continue
        terms = [v for j, w in a["normal"] for v in (j + 1, w)]
        lines.append(
            " ".join(
                map(str, ["Q", study.TIPS, len(a["normal"]), b[k], *a["ranks"], *terms])
            )
        )
    require(len(lines) > 0, "no positive panels")
    header = (d / (name + ".txt")).read_text().splitlines()[0].split()
    (dest / "panels.txt").write_text(
        f"PROJECTIONS1 {header[1]} {len(lines)}\n" + "\n".join(lines) + "\n"
    )
    args = json.loads((source / "command.json").read_bytes())["command"]
    i = args.index("--growth")
    args[i:i] = ["--projections", "panels.txt", str(len(lines)), "all"]
    start = monotonic()
    run = subprocess.run([binary, *args], cwd=dest, capture_output=True, check=False)
    (dest / "stdout").write_bytes(run.stdout)
    (dest / "stderr").write_bytes(run.stderr)
    (dest / "command.json").write_bytes(
        encode(
            {
                "command": args,
                "seconds": monotonic() - start,
                "binary": sha(binary.read_bytes()),
            }
        )
    )
    require(run.returncode == 0, run.stderr)
    v = stats(dest)
    require(
        v["status"] == "verified" and v["proj_kept"] == len(lines),
        "missing checked rows",
    )
    print(mode, name, v["lower"], v["pack_n"] / v["pack_d"], v["work"], flush=True)


if __name__ == "__main__":
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument("study", type=Path)
    cli.add_argument("binary", type=Path)
    cli.add_argument("modes", nargs="+")
    args = cli.parse_args()
    for mode in args.modes:
        for name in study.HELD:
            replay(args.study, args.binary.resolve(), name, mode)
