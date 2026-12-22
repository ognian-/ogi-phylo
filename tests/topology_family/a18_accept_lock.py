"""Generate and freeze A18 orderings with no extended grammar access."""
import csv
from fractions import Fraction
from hashlib import sha256
import json
from pathlib import Path
import subprocess
import sys


def check(ok, message):
    if not ok:
        raise ValueError(message)


def read(path):
    with path.open() as f:
        return list(csv.DictReader(f, delimiter="\t"))


def write(path, fields, rows):
    with path.open("w") as f:
        print(fields.replace(" ", "\t"), file=f)
        for row in rows:
            print(*row, sep="\t", file=f)


def digest(path):
    h = sha256()
    with path.open("rb") as f:
        while chunk := f.read(1 << 20):
            h.update(chunk)
    return h.hexdigest()


PANELS = ("J", "N1", "N2", "N3", "N4")


def folder(root):
    return root / "larch3-A17-B17.qrfvZtIE/acceptance"


def baseline(root, d, tag):
    if tag == "J":
        return folder(root) / "joint-result", "repriced.tsv"
    return d / tag, "reprice.tsv"


def count(path):
    r = json.loads((path / "RESULT.json").read_text())
    check(r["complete"] is True and r["global_coverage"] is False and r["score"] == 629, "wrong d10 baseline")
    return r["named_count"]


def main():
    root, d = (Path(s).resolve() for s in sys.argv[1:])
    a17 = folder(root)
    excluded = {r["parent"] for r in read(a17 / "scout.splits.tsv")[::2]}
    check(len(excluded) == 8192, "wrong calibration menu")
    protocol = d / "protocol.txt"
    lock = [(digest(protocol), protocol.name)]
    panels = []
    for i, tag in enumerate(PANELS):
        base, grammar = baseline(root, d, tag)
        raw, n = base / grammar, count(base)
        limit = 32768 if i == 0 else 4096
        exclude = d / "exclude.txt"
        exclude.write_text("".join(m + "\n" for m in sorted(excluded)))
        cmd = [d / "nominate", d / "obs.txt", raw, n, str(1801000 + i), str(limit), exclude, d / tag]
        info = subprocess.check_output(cmd, text=True).strip().split("\t")
        features = d / f"{tag}.features.tsv"
        rows = read(features)
        check(len(rows) == int(info[-1]), "changed candidate count")
        for j, r in enumerate(rows):
            check(r["m"] not in excluded and int(r["id"]) == j, "candidate leakage")
            excluded.add(r["m"])
        methods = {"first": lambda r: 0, "shuffle": lambda r: int(r["shuffle"]),
                   "direct": lambda r: int(r["direct"]), "inside": lambda r: int(r["inside"]),
                   "joint": lambda r: Fraction(int(r["inside"])*int(r["marked"]), int(r["p_inside"]))}
        ranks = d / f"{tag}.ranks.tsv"
        orders = [sorted(rows, key=fn, reverse=True) for fn in methods.values()]
        write(ranks, " ".join(methods), ((r["id"] for r in idx) for idx in zip(*orders, strict=True)))
        for file in (features, d / f"{tag}.splits.tsv", ranks):
            lock.append((digest(file), file.name))
        panels.append((tag, *info, n))
        print(*panels[-1], flush=True)
    table = d / "d10-accept-panels.tsv"
    write(table, "panel draws neutral absent held_out offers incumbent", panels)
    lock.append((digest(table), table.name))
    (d / "d10-accept-lock.sha256").write_text("".join(f"{h}  {name}\n" for h, name in lock))


if __name__ == "__main__":
    main()
