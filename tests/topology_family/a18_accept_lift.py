"""Exploratory profile lifts, computed after the sealed rankings were scored."""
import subprocess
import sys
from pathlib import Path

from a18_accept_lock import PANELS, baseline, check, count, read, write


def main():
    root, d = (Path(s).resolve() for s in sys.argv[1:])
    reports = []
    for tag in (*PANELS[1:], "J"):
        base, grammar = baseline(root, d, tag)
        path = d / f"{tag}.lift.tsv"
        with path.open("w") as out:
            subprocess.run([d / "lift", d / "obs.txt", base / grammar, count(base), d / f"{tag}.features.tsv"],
                           stdout=out, check=True)
        measured = read(d / f"{tag}.solo.tsv")
        data = read(path)
        for actual, r in zip(measured, data, strict=True):
            check(actual["offer"] == r["offer"], "index mismatch")
            r["actual"] = int(actual["actual"])
            check(0 <= int(r["d0"]) <= int(r["d1"]) <= int(r["d2"]) <= r["actual"], "unsound local lift")
        total = sum(r["actual"] for r in data)
        for mode in ("d0", "d1", "d2"):
            exact = sum(int(r[mode]) == r["actual"] for r in data)
            bound = sum(int(r[mode]) for r in data)
            order = sorted(data, key=lambda r: int(r[mode]), reverse=True)
            print(tag, mode, exact, len(data), bound/total, flush=True)
            for k in (16,64,256,1024):
                reports.append((tag, mode, len(data), exact, sum(int(r["capped"]) for r in data),
                                sum(int(r["triples"]) for r in data), sum(int(r["extensions"]) for r in data),
                                bound, total, k, sum(r["actual"] for r in order[:k])))
    write(d / "d10-accept-lift.tsv",
          "panel depth offers exact capped triples extensions bound standalone_total k captured", reports)


if __name__ == "__main__":
    main()
